#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat seam=rubber(0x0b0c10), liner=rubber(0x191b20);
constexpr Mat black{0x08090a,.79f}, trim{0x18191b,.34f,.24f}, dark=steel(0x384047,.39f);
constexpr Mat alloy=steel(0xa8a9a6,.31f), polish=steel(0xd2d3cf,.19f);
constexpr Mat ruby{0x8c0911,.19f,.32f,.18f}, amber{0xe3630b,.24f,.25f,.24f};
constexpr V3 along{1,0,0}, across{0,1,0};
constexpr float axle=1.225f, nose=2.213f, tail=-2.098f, base=.128f;
constexpr float frontCut=.367f, rearCut=.387f;
constexpr float sillBack=-axle+rearCut, sillFront=axle-frontCut;
constexpr float scuttle=.967f, latch=2.193f, doorFront=.76f, quarter=-.934f, deck=-1.84f;

// Stations are measured from the axle midpoint. Only the overhangs wrap in plan.
V3 point(float x,float y,float z) {
    const float turn=.083f*y*y+.085f*smooth(.757f,.948f,y);
    return {x-turn*smooth(1.64f,nose,x)+.058f*smooth(.81f,.97f,y)*smooth(-1.76f,tail,x),y,z};
}

float breadth(float x) {
    return section(x,{{tail,.955f},{-1.87f,.976f},{-1.31f,.985f},{-.948f,.971f},
        {-.54f,.914f},{.08f,.878f},{.604f,.892f},{1.08f,.938f},{1.36f,.947f},{1.82f,.941f},{nose,.916f}});
}

float rail(float x) {
    return section(x,{{tail,.761f},{-1.89f,.79f},{-1.23f,.776f},{-.92f,.767f},
        {-.46f,.758f},{.34f,.713f},{.797f,.698f},{1.22f,.71f},{1.55f,.667f},
        {1.86f,.576f},{2.06f,.488f},{nose,.39f}});
}

float belt(float x) {
    return section(x,{{tail,.453f},{-1.21f,.461f},{0,.456f},{1.48f,.429f},{nose,.356f}});
}

float sole(float x) {
    return base+.094f*smooth(-1.59f,tail,x)-.008f*smooth(1.6f,nose,x);
}

V3 side(float x,float z) {
    const float inset=.018f*smooth(.277f,base,z)+.014f*smooth(.685f,.36f,z)*smooth(.2f,.31f,z);
    return point(x,breadth(x)-inset,z);
}

template<class Curve>
void piping(Geo g,Mat m,int count,Curve curve,float r=.003f) {
    V3 a=curve(0.f);
    for(int i=1;i<=count;++i) {
        const V3 b=curve(float(i)/count);
        g.tube(a,b,r,m,4,false);
        a=b;
    }
}

// Cut a duct into a rectangular patch. Its ramp sinks into the panel from the narrow
// upstream end, with two diverging fences and a dark transverse throat at the heel.
template<class SurfaceAt>
void intake(Geo g,Mat paint,SurfaceAt surface,V3 inward,float center,float span,bool flank) {
    const auto lip=[&](float u,float sign) {
        const float width=section(u,{{0,.94f},{.086f,1},{.25f,.87f},{.65f,.39f},{1,.142f}});
        return center+span*width*sign;
    };
    const auto rim=[&](float u,float t){return surface(u,lerp(lip(u,-1),lip(u,1),t));};
    const auto ramp=[&](float u,float t){return rim(u,t)+inward*((1-u)*(1-.18f*u));};
    for(float sign:{-1.f,1.f}) {
        const bool high=sign>0;
        skin(g,paint,14,3,[&](float u,float v){
            const float at=lip(u,sign);
            return surface(u,high?lerp(at,1.f,v):at*v);
        },flank);
        skin(g,paint,14,2,[&](float u,float v){return lerp(rim(u,high),ramp(u,high),v);},high!=flank);
    }
    skin(g,paint,14,4,ramp,flank);
    skin(g,black,5,1,[&](float u,float v){return lerp(rim(0,u),ramp(0,u),v);},!flank);
    piping(g,seam,4,[&](float u){return rim(0,u);},.0035f);
}

V3 lid(float x,float t) {
    const float z=section(x,{{scuttle,.788f},{1.21f,.752f},{1.58f,.677f},{1.84f,.596f},
        {2.06f,.484f},{latch,.397f},{nose,.385f}});
    const float drop=lerp(.023f,.006f,smooth(1.5f,nose,x));
    return point(x,t*(.548f-.017f*smooth(scuttle,latch,x)),z-drop*t*t);
}

void bonnet(Geo g,Mat paint) {
    constexpr float heel=1.238f, toe=1.593f;
    const auto run=[&](float a,float b,int n){
        skin(g,paint,n,8,[&](float u,float v){return lid(lerp(a,b,u),v);});
    };
    run(scuttle,heel,5);
    intake(g,paint,[](float u,float v){return lid(lerp(heel,toe,u),v);},-Up*.048f,.529f,.106f,false);
    run(toe,latch,14);
    const auto top=[](float u,float v){return lid(lerp(scuttle,latch,u),v);};
    const auto inner=[&](float u,float v){return top(u,v)-Up*(.009f+.091f*std::sin(Pi*u)*(1-v*v*v));};
    skin(g,trim,18,5,inner,true);
    skin(g,seam,22,1,[&](float u,float v){return lerp(top(u,1),inner(u,1),v);});
    piping(g,seam,23,[&](float u){return top(u,1);},.0036f);
    for(float end:{0.f,1.f}) {
        skin(g,seam,8,1,[&](float u,float v){return lerp(top(end,u),inner(end,u),v);},end>0);
        piping(g,seam,8,[&](float u){return top(end,u);});
    }
}

void tub(Geo g) {
    const auto rim=[](float u,float v){return lid(lerp(scuttle,latch,u),v);};
    const auto bottom=[](float u,float v){return V3{lerp(.985f,2.072f,u),.49f*v,.302f};};
    skin(g,liner,2,2,bottom);
    skin(g,trim,19,2,[&](float u,float v){return lerp(rim(u,1),bottom(u,1),v);},true);
    for(float end:{0.f,1.f})
        skin(g,trim,7,1,[&](float u,float v){return lerp(rim(end,u),bottom(end,u),v);},end==0);
    g.box({1.737f,.231f,.385f},{.427f,.46f,.12f},dark);
    for(int j=0;j<13;++j) {
        const float x=1.542f+.032f*j;
        g.quad({x,0,.446f},{x+.019f,0,.446f},{x+.019f,.46f,.446f},{x,.46f,.446f},black);
    }
    g.tube({1.01f,.459f,.621f},{2.02f,.459f,.357f},.016f,alloy,8);
}

void arch(Geo g,Mat paint,bool front) {
    const float center=front?axle:-axle, cut=front?frontCut:rearCut;
    const float hub=front?.324f:.339f, rise=front?.355f:.381f, inside=front?.47f:.597f;
    const auto arc=[&](float u){return side(center-cut*std::cos(Pi*u),hub+rise*std::sin(Pi*u));};
    const auto tunnel=[&](V3 p,float v){p.y=lerp(p.y,inside,v);return p;};
    skin(g,paint,28,3,[&](float u,float v){
        const V3 p=arc(u);
        return side(p.x,lerp(p.z,rail(p.x),v));
    },true);
    skin(g,paint,28,1,[&](float u,float v){return tunnel(arc(u),.046f*v);});
    skin(g,liner,28,1,[&](float u,float v){return tunnel(arc(u),lerp(.046f,1.f,v));});
    const V3 axis{center,inside,hub};
    for(int i=0;i<28;++i)
        g.tri(axis,tunnel(arc(float(i)/28),1),tunnel(arc(float(i+1)/28),1),black);
    for(float sign:{-1.f,1.f}) {
        const float x=center+sign*cut;
        skin(g,liner,4,1,[&](float u,float v){return tunnel(side(x,lerp(sole(x),hub,u)),v);},sign>0);
    }
    g.quad({center-cut,inside,sole(center-cut)},{center-cut,inside,hub},
           {center+cut,inside,hub},{center+cut,inside,sole(center+cut)},black);
    skin(g,black,1,1,[&](float u,float v){return V3{center+cut*(2*u-1),v*inside,base};},true);
}

void flanks(Geo g,Mat paint) {
    for(bool front:{true,false}) arch(g,paint,front);
    const auto band=[](float x,float t,bool upper){
        return side(x,upper?lerp(belt(x)+.009f,rail(x),t):lerp(sole(x),belt(x)-.009f,t));
    };
    const auto strip=[&](float a,float b,int n,bool upper){
        skin(g,paint,n,4,[&](float u,float v){return band(lerp(a,b,u),v,upper);},true);
    };
    for(bool upper:{false,true}) {
        const float a=upper?-.519f:-.69f, b=upper?.388f:-.244f;
        strip(sillBack,a,5,upper);
        intake(g,paint,[&](float u,float v){return band(lerp(a,b,u),v,upper);},
               -across*(upper?.105f:.074f),upper?.613f:.588f,upper?.314f:.246f,true);
        strip(b,sillFront,upper?8:14,upper);
        strip(axle+frontCut,nose,14,upper);
        if(!upper) strip(tail,-axle-rearCut,9,false);
    }

    // Four vertical exits behind each rear wheel. The trailing edge of each blade
    // rolls inward to reveal a narrow field of shadow.
    constexpr float vents=-1.999f, pitch=.054f;
    strip(tail,vents,4,true);
    strip(vents+4*pitch,-axle-rearCut,4,true);
    for(int i=0;i<4;++i) {
        const auto louvre=[&](float u,float v){
            return band(vents+pitch*(i+u),v,true);
        };
        for(float at:{0.f,.86f})
            skin(g,paint,3,1,[&](float u,float v){return louvre(u,at+.14f*v);},true);
        skin(g,paint,4,3,[&](float u,float v){
            return louvre(.35f+.65f*u,.14f+.72f*v)-across*(.031f*(1-u)*(1-u));
        },true);
        skin(g,black,1,2,[&](float u,float v){
            return louvre(.35f*u,.14f+.72f*v)-across*(.031f*u);
        },true);
        for(float v:{.14f,.86f})
            skin(g,paint,4,1,[&](float u,float t){
                const float r=u<.35f?u/.35f:(1-u)/.65f;
                return louvre(u,v)-across*(.031f*t*r*r);
            },v>.5f);
    }

    // Solve the intersections of the black waist line and each arch.
    const auto cutAt=[](bool front,float sign) {
        const float x=front?axle:-axle, r=front?frontCut:rearCut;
        float at=x+sign*r;
        for(int i=0;i<3;++i) {
            const float f=(belt(at)-(front?.324f:.339f))/(front?.355f:.381f);
            at=x+sign*r*std::sqrt(1-f*f);
        }
        return at;
    };
    const auto lower=[&](float a,float b,int n,float from,float to) {
        skin(g,seam,n,2,[&](float u,float v){
            const float x=lerp(from,to,u);
            return side(x,belt(x)+.009f*(2*v-1))+across*(.001f+.002f*std::sin(Pi*v));
        },true);
        skin(g,black,n,1,[&](float u,float v){
            const float x=lerp(a,b,u);
            return lerp(V3{x,0,sole(x)},side(x,sole(x)),v);
        },true);
    };
    lower(tail,-axle-rearCut,12,tail,cutAt(false,-1));
    lower(sillBack,sillFront,23,cutAt(false,1),cutAt(true,-1));
    lower(axle+frontCut,nose,16,cutAt(true,1),nose);
    skin(g,paint,21,3,[](float u,float v){
        const float x=lerp(sillBack,sillFront,u);
        return side(x,base+.105f*v)+across*(.018f*std::sin(.999f*Pi*v));
    },true);
    piping(g,seam,14,[](float u){return side(lerp(-.16f,.764f,u),.24f);});
    // Deep relief between the clamshell and door, with a stack of narrow vanes.
    const auto gap=[](float u,float v){
        const float x=.76f-.032f*std::sin(Pi*v)+u*(.021f+.026f*v);
        return side(x,lerp(.24f,rail(x),v))+across*.004f;
    };
    skin(g,black,2,10,gap,true);
    for(int i=0;i<7;++i) {
        const float v=.526f+.064f*i;
        const V3 step=across*.002f;
        g.quad(gap(0,v)+step,gap(0,v+.018f)+step,gap(1,v+.018f)+step,gap(1,v)+step,dark);
    }
    piping(g,seam,8,[](float u){return side(-.16f-.193f*(1-(1-u)*(1-u)),.24f+.34f*u);});
    piping(g,seam,3,[](float u){return side(-.353f,.733f+.022f*u);});
    g.tube(side(-.302f,.746f),side(-.302f,.746f)+across*.007f,.01f,trim,8);
    const V3 stand=across*.003f;
    g.quad(side(-.779f,.477f)+stand,side(-.779f,.495f)+stand,
           side(-.642f,.495f)+stand,side(-.642f,.477f)+stand,alloy);
    piping(g,seam,5,[](float u){return side(-1.03f+.096f*u,.697f+.07f*u);});
    g.box(side(.846f,.493f),{.022f,.012f,.107f},seam);
    g.box(side(.846f,.521f)+across*.006f,{.009f,.006f,.021f},alloy);
    g.ellipsoid(side(1.758f,.498f),{.026f,.009f,.013f},amber,10,4);
}


// The glass shares its edges with the painted returns. The windscreen bows forward
// to the rear edge of the nose panel, with the side panes well inside the mirrors.
V3 sill(float x) {
    const float y=section(x,{{deck,.772f},{quarter,.804f},{-.352f,.811f},{.39f,.802f},{doorFront,.775f}});
    const float h=section(x,{{deck,.836f},{quarter,.819f},{-.352f,.795f},{.35f,.763f},{doorFront,.744f}});
    return {x,y,h};
}

V3 roof(float u,float v) {
    const float q=1-v*v;
    return {lerp(-.644f-.034f*q,.157f+.062f*q,u),(.582f+.018f*std::sin(Pi*u))*v,
            1.073f+.036f*q+.015f*std::sin(Pi*u)};
}

V3 window(float u,float v) {
    const V3 a=sill(lerp(quarter,doorFront,u)), b=roof(u,1);
    return lerp(a,b,v)+across*(.014f*std::sin(Pi*v));
}

V3 windscreen(float u,float v) {
    const V3 a=sill(doorFront);
    const V3 bottom{lerp(scuttle,a.x,v*v),a.y*v,lerp(.788f,a.z,v*v)};
    return lerp(bottom,roof(1,v),u)+V3{.029f*(1-v*v),.014f*v,.014f*(1-v*v)}*std::sin(Pi*u);
}

V3 backlight(float u,float v) {
    const V3 a{deck,.621f*v,.848f-.012f*v*v};
    return lerp(a,roof(0,v),u)+Up*(.018f*(1-v*v)*std::sin(Pi*u));
}

V3 surround(float x) {
    if(x<deck) return {x,.772f,lerp(.809f,.836f,smooth(tail,deck,x))};
    if(x<doorFront) return sill(x);
    if(x<scuttle) return lerp(sill(doorFront),lid(scuttle,1),(x-doorFront)/(scuttle-doorFront));
    return lid(x,1);
}

V3 shoulder(float x,float v) {
    const V3 a=surround(x), b=side(x,rail(x));
    const float peak=section(x,{{tail,.809f},{-1.84f,.836f},{-1.24f,.824f},{quarter,.819f},
        {-.36f,.795f},{.37f,.762f},{.76f,.744f},{1.137f,.76f},{1.44f,.733f},
        {1.76f,.659f},{2.043f,.521f},{nose,.394f}});
    const float swell=smooth(.762f,1.07f,x);
    const float h=section(v,{{0,a.z},{.103f,lerp(a.z,peak,.13f+.79f*swell)},
        {.48f,peak},{.79f,lerp(peak,b.z,.23f)},{.938f,lerp(peak,b.z,.61f)},{1,b.z}});
    return point(x,lerp(a.y,b.y,v),h);
}

void wings(Geo g,Mat paint) {
    const auto run=[&](float a,float b,int n,bool wheel=false){
        skin(g,paint,n,9,[&](float u,float v){
            return shoulder(lerp(a,b,wheel?.5f-.5f*std::cos(Pi*u):u),v);
        });
    };
    run(tail,deck,7);
    run(deck,-axle-rearCut,4);
    run(-axle-rearCut,sillBack,28,true);
    run(sillBack,doorFront,20);
    run(doorFront,sillFront,3);
    run(sillFront,scuttle,3);
    run(scuttle,axle+frontCut,14);
    run(axle+frontCut,nose,18);

    skin(g,paint,1,8,[](float u,float v){return lid(lerp(latch,nose,u),v);});
    // The corners of the screen sit behind the center of the cowl.
    skin(g,paint,10,4,[](float u,float v){
        const V3 edge=u<.7f?lid(scuttle,u/.7f):lerp(lid(scuttle,1),sill(doorFront),(u-.7f)/.3f);
        return lerp(edge,windscreen(0,u),v);
    });
    skin(g,paint,7,10,[](float u,float v){
        const float x=lerp(tail,deck,u), y=.772f*v;
        const float t=std::min(1.f,y/.621f);
        return point(x,y,surround(x).z+.012f*(1-t*t)*u);
    });
    for(float x:{quarter,doorFront})
        piping(g,seam,6,[&](float u){return shoulder(x,u);});
    piping(g,seam,10,[](float u){return shoulder(lerp(scuttle,nose,u),.012f);});
}

void canopy(Geo g,Mat paint) {
    skin(g,paint,10,12,roof);
    skin(g,glass(),14,14,windscreen,true);
    const auto corner=[](float v){return .106f*(1-v)*(1-v);};
    skin(g,trim,3,8,[&](float u,float v){return window(u*corner(v),v);},true);
    skin(g,glass(),14,8,[&](float u,float v){return window(lerp(corner(v),1.f,u),v);},true);
    skin(g,glass(),12,10,backlight);
    skin(g,paint,14,6,[](float u,float v){
        const V3 a=backlight(u,1), b=sill(lerp(deck,quarter,u));
        const V3 front=window(0,1-v);
        const V3 bow=front-lerp(roof(0,1),sill(quarter),v);
        return lerp(a,b,v)+bow*u+Up*(.019f*std::sin(Pi*v)*std::sin(Pi*u));
    });
    // Slim painted header, A posts and substantial swept rear pillars.
    for(float end:{0.f,1.f}) {
        piping(g,seam,12,[&](float t){return windscreen(end,t);},.009f);
        piping(g,seam,10,[&](float t){return backlight(end,t);},.009f);
        piping(g,seam,13,[&](float t){return window(t,end);},.008f);
    }
    piping(g,paint,12,[](float t){return roof(t,.985f);},.019f);
    piping(g,paint,11,[](float t){return roof(.976f,t);},.014f);
    piping(g,paint,11,[](float t){return roof(.024f,t);},.014f);
    piping(g,paint,9,[](float t){return window(1,t);},.021f);
    piping(g,seam,9,[](float t){return window(.981f,t);},.008f);
    piping(g,paint,11,[](float t){return window(0,t);},.037f);
    piping(g,seam,11,[](float t){return window(.034f,t);},.012f);
    piping(g,seam,12,[](float t){return backlight(t,1);},.008f);
    piping(g,paint,12,[](float t){return backlight(t,1)+across*.017f;},.016f);
    for(float post:{.345f,.757f}) {
        const auto bar=[&](float u){return window(post+(post>.5f?.157f:-.044f)*u,u);};
        piping(g,seam,7,bar,post>.5f?.008f:.015f);
        if(post<.5f) piping(g,dark,7,[&](float u){return bar(u)+across*.013f;},.004f);
    }

    // Narrow raised lips over paired vent slots in the transparent engine cover.
    for(int i=0;i<10;++i) {
        const float row=.066f+i*.092f;
        const auto slot=[&](float u,float v){
            const float w=lerp(.052f,.759f-.035f*row,v);
            const float arch=std::sin(Pi*v);
            return backlight(row+u*.041f+.018f*arch,w)+Up*(.003f+.013f*arch*u);
        };
        skin(g,trim,1,8,slot);
        skin(g,glass(0x60777d),2,8,[&](float u,float v){
            return lerp(slot(1,v),backlight(row+.088f,lerp(.052f,.759f-.035f*row,v)),u);
        });
        piping(g,steel(0x798686,.26f),7,[&](float v){return slot(1,v);},.0035f);
    }
}

void engineBay(Geo g) {
    // Cross-braced engine cradle, twin finned intercoolers and the intake plenums.
    g.quad({-1.907f,0,.675f},{-.61f,0,.675f},{-.61f,.632f,.675f},{-1.907f,.632f,.675f},black);
    g.quad({-.607f,0,.675f},{-.607f,0,1.087f},{-.607f,.586f,1.065f},{-.607f,.661f,.675f},trim);
    g.box({-1.233f,.339f,.788f},{.49f,.253f,.103f},dark);
    g.box({-1.233f,.339f,.841f},{.486f,.248f,.011f},alloy);
    for(int i=0;i<12;++i) {
        const float y=.227f+.0198f*i;
        g.quad({-1.448f,y,.848f},{-1.017f,y,.848f},{-1.017f,y+.012f,.848f},{-1.448f,y+.012f,.848f},dark);
    }
    g.box({-1.112f,.121f,.794f},{.49f,.145f,.083f},Mat{0x992724,.67f});
    for(int i=0;i<4;++i)
        g.tube({-1.29f+.112f*i,.117f,.814f},{-1.29f+.112f*i,.239f,.734f},.032f,alloy,8);
    g.tube({-.996f,.341f,.792f},{-.82f,.341f,.792f},.062f,trim,12);
    g.tube({-.82f,.341f,.792f},{-.866f,.124f,.792f},.062f,alloy,12);
    g.tube({-1.458f,.345f,.787f},{-1.674f,.435f,.723f},.054f,alloy,10);
    g.tube({-.723f,.54f,.939f},{-1.278f,0,.867f},.012f,trim,7);
    g.tube({-1.278f,0,.867f},{-1.72f,.493f,.792f},.012f,trim,7);
}

void mirror(Geo g,Mat paint) {
    g.cone({.616f,.797f,.745f},{.663f,.867f,.795f},.034f,.023f,paint,10);
    // Rounded shell tapers into a narrow tip. The rear lip faces in towards the driver.
    const auto shell=[](float u,float v){
        const float angle=Tau*v;
        const float y=.096f*std::cos(angle), z=.05f*std::sin(angle);
        const float scale=std::sqrt(1-u*u);
        return V3{.604f+.132f*u-.216f*y*scale,.911f+y*scale,.818f+(z+.139f*y)*scale};
    };
    skin(g,paint,7,16,shell,true);
    skin(g,seam,2,16,[&](float u,float v){
        return lerp(shell(0,v),V3{.604f,.911f,.818f},.153f*u)-along*(.003f*u);
    });
    skin(g,steel(0xb8c6cf,.12f),3,16,[&](float u,float v){
        return lerp(shell(0,v),V3{.604f,.911f,.818f},lerp(.153f,1.f,u))-along*(.003f+.009f*u);
    });
}


// Closed pop-up doors above the fixed driving lights. All four edges follow the
// fender crown, including the unusually steep turn into the nose.
void headlamps(Geo g) {
    const auto lens=[](float u,float v){
        const float x=lerp(1.924f,2.181f,u)-.014f*smooth(.8f,1,v)*u;
        const float inset=.064f+.014f*u;
        const float outside=.812f-.052f*smooth(.78f,1,u);
        return shoulder(x,lerp(inset,outside,v));
    };
    const auto face=[&](float u,float v,float d){
        return lens(u,v)+V3{.64f*d,0,d};
    };
    skin(g,trim,8,9,[&](float u,float v){return face(u,v,.0032f);});
    const auto insert=[&](float lo,float hi,float from,float to,Mat m,float d){
        skin(g,m,4,4,[&](float u,float v){return face(lerp(lo,hi,u),lerp(from,to,v),d);});
    };
    // The rectangular driving lamp and shorter amber indicator share a ribbed cover.
    insert(.057f,.951f,.041f,.951f,dark,.0045f);
    insert(.088f,.337f,.074f,.917f,alloy,.006f);
    insert(.367f,.913f,.061f,.582f,black,.006f);
    skin(g,polish,6,6,[&](float u,float v){
        const float dish=std::sin(Pi*u)*std::sin(Pi*v);
        return face(.398f+.483f*u,.087f+.467f*v,.011f-.004f*dish);
    });
    insert(.504f,.774f,.152f,.485f,lit(0xfff4d9,3.6f),.0105f);
    insert(.429f,.836f,.606f,.929f,trim,.006f);
    insert(.493f,.771f,.633f,.899f,amber,.008f);
    for(int i=0;i<9;++i) {
        const float t=.092f+i*.095f;
        skin(g,polish,3,1,[&](float u,float v){return face(.096f+.235f*u,t+.026f*v,.008f+.003f*v);});
        skin(g,alloy,4,1,[&](float u,float v){return face(.353f+.55f*u,t+.008f*v,.012f);});
    }
    for(float edge:{0.f,1.f}) {
        piping(g,seam,8,[&](float u){return face(u,edge,.006f);},.006f);
        piping(g,seam,7,[&](float u){return face(edge,u,.006f);},.006f);
    }
    skin(g,clear(43),8,8,[&](float u,float v){
        return face(u,v,.012f+.005f*std::sin(Pi*u)*std::sin(Pi*v));
    });
    const auto door=[](float u,float v){
        return shoulder(lerp(1.66f,1.886f,u),lerp(.064f,.812f,v))+Up*.001f;
    };
    for(float edge:{0.f,1.f}) {
        piping(g,seam,6,[&](float u){return door(u,edge);},.0026f);
        piping(g,seam,8,[&](float u){return door(edge,u);},.0026f);
    }
}

V3 fascia(bool front,float y,float z) {
    const float x=front?nose:tail;
    const float turn=front?.031f*smooth(.22f,.12f,z):.034f*smooth(.31f,.196f,z);
    return point(x,y,z)+along*(turn*smooth(.91f,.72f,y));
}

// Fill the space between two heights around a radiused opening. Run the returns
// back to a second, smaller perimeter so the opening has depth at grazing angles.
void opening(Geo g,Mat paint,bool front,float left,float rightEdge,float low,float high,
             float y0,float y1,float z0,float z1,float radius) {
    const float x=front?nose:tail;
    const bool middle=y0==0;
    const auto bounds=[&](float z,bool rightSide){
        const float h=rightSide?rightEdge:left;
        return h<0?side(x,z).y:h;
    };
    const auto edge=[&](float t,bool rightSide){
        const float corner=std::max(0.f,radius-(z1-z0)*std::min(t,1-t));
        const float shy=radius-std::sqrt(std::max(0.f,radius*radius-corner*corner));
        const float flare=front?.026f*(1-t)*(1-t):.016f*t;
        return rightSide?y1-shy-flare:(middle?0.f:y0+shy+.007f*(1-t));
    };
    const auto lip=[&](float u,float v,float depth){
        const float y=lerp(edge(v,false),edge(v,true),u);
        const float z=lerp(z0,z1,v);
        const V3 a=fascia(front,y,z);
        const float center=middle?0:.5f*(y0+y1);
        const V3 b=a+V3{front?-.097f:.054f,.043f*(center-y),.12f*(.5f*(z0+z1)-z)};
        return lerp(a,b,depth);
    };
    for(bool upper:{false,true}) {
        skin(g,paint,16,3,[&](float u,float v){
            const float z=upper?lerp(z1,high,v):lerp(low,z0,v);
            return fascia(front,lerp(bounds(z,false),bounds(z,true),u),z);
        },!front);
        if(upper || !middle) {
            skin(g,paint,4,12,[&](float u,float v){
                const float z=lerp(z0,z1,v);
                const float t=edge(v,upper), b=bounds(z,upper);
                return fascia(front,upper?lerp(t,b,u):lerp(b,t,u),z);
            },!front);
            skin(g,front?paint:trim,12,2,[&](float u,float v){return lip(upper,u,v);},upper!=front);
        }
        skin(g,front?paint:trim,14,2,[&](float u,float v){return lip(u,upper,v);},upper==front);
    }
    skin(g,black,12,12,[&](float u,float v){return lip(u,v,1);},!front);
}

void frontBumper(Geo g,Mat paint) {
    const float middle=belt(nose);
    opening(g,paint,true,0,.557f,.12f,middle-.009f,0,.508f,.198f,.315f,.037f);
    opening(g,paint,true,.557f,-1,.12f,middle-.009f,.604f,.805f,.198f,.315f,.023f);
    skin(g,seam,22,1,[&](float u,float v){
        const float z=middle-.009f+.018f*v;
        return fascia(true,side(nose,z).y*u,z);
    });
    for(bool outer:{false,true}) {
        skin(g,paint,12,3,[&](float u,float v){
            const V3 p=outer?shoulder(nose,u):lid(nose,u);
            return lerp(fascia(true,p.y,middle+.009f),p,v)+along*(.004f*std::sin(Pi*v));
        });
    }
    const auto lip=[](float u,float v) {
        const float y=side(nose,.12f).y*u;
        return fascia(true,y,.12f)+V3{.009f*v,.007f*v*u,-.016f*v};
    };
    skin(g,trim,26,2,lip,true);
    skin(g,black,26,1,[&](float u,float v){
        return lerp(lip(u,1),V3{1.91f,.911f*u,.117f},v);
    },true);
    for(int j=0;j<6;++j) {
        const float z=.216f+.016f*j;
        skin(g,trim,9,1,[&](float u,float v){return fascia(true,.478f*u,z+.004f*v)-along*.084f;});
    }
}

// Flat woven strips share one shadow field behind the lenses and plate.
void grille(Geo g) {
    constexpr float bottom=.505f, top=.752f;
    for(float slope:{-.85f,.85f}) {
        for(int i=-9;i<=44;++i) {
            const float start=.024f*i;
            const auto wire=[&](float z,float w){
                const float y=clamp(start+slope*(z-bottom)+w,0,.865f);
                return V3{-2.064f+.014f*smooth(.81f,.87f,y),y,z};
            };
            const float a=bottom-start/slope, b=bottom+(.865f-start)/slope;
            const float lo=std::max(bottom,std::min(a,b)), hi=std::min(top,std::max(a,b));
            if(hi<=lo) continue;
            g.quad(wire(lo,0),wire(hi,0),wire(hi,.0035f),wire(lo,.0035f),steel(0x434449,.48f));
        }
    }
}

void lights(Geo g) {
    for(float y:{.581f,.768f}) {
        const bool outside=y>.7f;
        const V3 p{-2.066f,y,.628f};
        g.tube(p+along*.034f,p-along*.013f,.087f,seam,24);
        g.cone(p-along*.013f,p-along*.022f,.084f,.077f,trim,24);
        g.cone(p-along*.022f,p-along*.029f,.076f,.069f,outside?amber:ruby,24);
        g.torus(p-along*.029f,along,.068f,.0025f,outside?amber:ruby,22,4);
        g.tube(p-along*.029f,p-along*.034f,.033f,outside?polish:ruby,16);
        if(!outside) g.tube(p-along*.034f,p-along*.037f,.026f,Mat{0x710815,.2f,.37f},16);
    }
    g.box({-2.095f,.755f,.325f},{.012f,.159f,.081f},trim);
    g.box({-2.102f,.755f,.325f},{.005f,.14f,.065f},ruby);
    for(int j=0;j<4;++j) {
        const float y=.699f+.033f*j;
        g.quad({-2.105f,y,.308f},{-2.105f,y,.342f},{-2.105f,y+.018f,.342f},
               {-2.105f,y+.018f,.308f},Mat{0xb62218,.29f,.29f,.19f});
    }
}

void apron(Geo g,Mat paint) {
    const float middle=belt(tail);
    opening(g,paint,false,0,-1,middle+.009f,rail(tail),0,.904f,.492f,.753f,.032f);
    skin(g,seam,22,1,[&](float u,float v){
        const float z=middle-.009f+.018f*v;
        return fascia(false,side(tail,z).y*u,z);
    },true);
    skin(g,paint,24,2,[](float u,float v){
        const V3 p=u<.75f?point(tail,.772f*u/.75f,.809f):shoulder(tail,(u-.75f)*4);
        return lerp(fascia(false,p.y,rail(tail)),p,v);
    },true);
    grille(g);
    lights(g);
    g.box({-2.071f,.101f,.628f},{.019f,.202f,.152f},trim);
    const V3 lock=side(tail,.504f)-across*.018f;
    g.box(lock-along*.004f,{.014f,.022f,.111f},seam);
    for(float h:{-.037f,.037f}) g.tube(lock+Up*h,lock+Up*h-along*.014f,.005f,alloy,7);

    // Scallops below the bumper feed the two shallow, upward-sloping tunnels.
    const auto lip=[](float t){
        const float y=side(tail,sole(tail)).y*t;
        const float lift=.092f*smooth(.139f,.211f,y)*smooth(.682f,.627f,y);
        return fascia(false,y,.191f+lift+.031f*smooth(.82f,.937f,y));
    };
    skin(g,paint,40,5,[&](float u,float v){
        const V3 p=lip(u);
        const float z=lerp(p.z,middle-.009f,v);
        return fascia(false,side(tail,z).y*u,z);
    },true);
    skin(g,trim,40,3,[&](float u,float v){
        const V3 p=lip(u);
        return lerp(p,V3{-1.688f,p.y,.151f},v);
    });
    for(float y:{.187f,.644f})
        g.quad({-2.05f,y,.212f},{-2.05f,y,.269f},{-1.713f,y,.156f},{-1.713f,y,.134f},trim);
}


// The wing is a continuation of the rear quarters. Both legs sweep inward
// and aft and join the cambered crosspiece with a rolled inside radius.
void wing(Geo g,Mat paint) {
    const auto blade=[](float u,float v,float layer){
        const float camber=std::sin(Pi*u);
        return V3{lerp(-2.094f,-1.839f,u)+.008f*v*v,.766f*v,
                  1.103f-.009f*u+.009f*camber-.002f*v*v-layer*(.012f+.016f*camber)};
    };
    for(float layer:{0.f,1.f}) {
        skin(g,paint,10,8,[&](float u,float v){return blade(u,v,layer);},layer>0);
        skin(g,paint,8,3,[&](float u,float v){
            const float radius=layer>0?.007f:-.003f;
            return blade(layer,u,v)+along*(radius*std::sin(Pi*v));
        },layer>0);
    }
    const auto upright=[&](float u,float v,float outside){
        const V3 root=shoulder(lerp(tail,-1.668f,u),lerp(.48f,.948f,outside));
        const V3 tip=blade(u,1,1-outside);
        const V3 lower=root-Up*.014f;
        return bezier(lower,lower+V3{-.086f*u,-.021f,.114f},
                      tip+V3{.044f*u,.051f+.041f*outside,-.047f-.056f*(1-outside)},tip,v);
    };
    for(float t:{0.f,1.f}) {
        skin(g,paint,10,10,[&](float u,float v){return upright(u,v,t);},t>0);
        skin(g,paint,10,4,[&](float u,float v){
            return upright(t,u,v)+along*((t-.5f)*.016f*std::sin(Pi*v));
        },t>0);
    }
}

void exhaustTips(Geo g,const Spec& s) {
    const auto collar=[](float u,float v) {
        const float a=Pi*(u-.5f);
        const float y=.102f*clamp(4.f*(u-.5f),-1.f,1.f);
        return V3{-2.098f-.004f*v,y+(.054f-.007f*v)*std::sin(a),.268f+(.057f-.008f*v)*std::cos(a)};
    };
    for(float sign:{-1.f,1.f}) {
        const auto edge=[&](float u,float v) {
            V3 p=collar(u,v);
            p.z=.268f+sign*(p.z-.268f);
            return p;
        };
        skin(g,alloy,24,1,edge,sign<0);
        skin(g,black,24,1,[&](float u,float v){
            return lerp(edge(u,1),V3{-2.099f,0,.268f},v);
        },sign<0);
    }
    for(float sign:{-1.f,0.f,1.f}) {
        const V3 center{s.tailpipe.x,s.tailpipe.y*sign,s.tailpipe.z};
        const float w=sign==0?.028f:.049f, h=sign==0?.028f:s.outlet;
        const auto lip=[&](float u,float x,float offset){
            const V2 n=dir(Tau*u);
            return center+V3{x,(w+offset)*n.x,(h+offset)*n.y};
        };
        skin(g,polish,20,1,[&](float u,float v){return lip(u,.001f*v,.0045f*v);});
        skin(g,dark,20,1,[&](float u,float v){return lip(u,.001f+.093f*v,.0045f);});
        skin(g,black,20,1,[&](float u,float v){return lip(u,.049f*v,0);},true);
    }
}

} // namespace

void f40(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    Geo half{body};
    const Mat paint=lacquer(s.color);
    flanks(half,paint);
    wings(half,paint);
    canopy(half,paint);
    engineBay(half);
    mirror(half,paint);
    headlamps(half);
    frontBumper(half,paint);
    apron(half,paint);
    wing(half,paint);
    if(hood) tub(half);
    bonnet({panel},paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    exhaustTips(g,s);
    g.tube({.921f,-.322f,.797f},{.826f,-.555f,.816f},.008f,trim,6);
    piping(g,seam,10,[](float u){
        V3 p=windscreen(.059f+.023f*u,.206f+.686f*u);
        p.y=-p.y;
        return p+Up*.008f;
    },.008f);
}

void f40Lamps(Geo g,Mat brake,bool reversing) {
    // Both states use the same triangles. The outboard amber light has a
    // white reversing center, separate from the inboard red stop annulus.
    for(float sign:{-1.f,1.f}) {
        const auto lens=[&](float u,float v){
            const V2 d=dir(Tau*u);
            const float r=lerp(.032f,.065f,v);
            return V3{-2.098f-.002f*std::sin(Pi*v),sign*.581f+r*d.x,.628f+r*d.y};
        };
        skin(g,brake,24,2,lens);
        const V3 p{-2.101f,sign*.768f,.628f};
        g.tube(p,p-along*.002f,.026f,reversing?lit(0xfff7e8,6):Mat{0xcec6b4,.21f,.46f},16);
    }
}

} // namespace night

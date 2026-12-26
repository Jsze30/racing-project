#include "NSCoachwork.h"

namespace night {
namespace {

constexpr float nose=2.2425f, tail=-2.2625f, axle=1.3025f, arch=.388f;
constexpr float deck=-1.915f, hoop=-.987f, header=.034f, cowl=.96f, lip=2.14f;
constexpr float floorZ=.128f;
constexpr V3 ahead{1,0,0}, out{0,1,0};
constexpr Mat joint=rubber(0x101116), shadow{0x06090c,.78f}, carbon{0x21242a,.30f,.42f};
constexpr Mat graphite=steel(0x454b54,.36f), alloy=steel(0x919ca5,.29f), chrome=steel(0xdce4e8,.18f);
constexpr Mat garnet{0x66091a,.16f,.36f}, marker{0xe77a16,.19f,.23f,.38f};
constexpr Mat enamel{0x101319,.16f,.34f};

template<class Curve>
void seam(Geo g,int steps,Curve path,float r=.0029f,Mat m=joint) {
    V3 a=path(0.f);
    for(int i=1;i<=steps;++i) {
        const V3 b=path(float(i)/steps);
        g.tube(a,b,r,m,4,false);
        a=b;
    }
}

// Bend the longitudinal stations into the wraparound ends and the foot of the windshield.
V3 point(float x,float y,float z) {
    const float bow=.195f*smooth(header,cowl,x)*smooth(1.58f,cowl,x)*smooth(.85f,.692f,y);
    const float front=smooth(1.71f,nose,x)*(.347f*y*y+.036f*smooth(.74f,.89f,y));
    const float rear=smooth(-1.7f,tail,x)*(.166f*y*y+.087f*smooth(.735f,.89f,y));
    return {x+rear-front-bow*sat(y/.65f)*sat(y/.65f),y,z};
}

float width(float x) {
    return section(x,{{tail,.891f},{-2.04f,.928f},{-1.64f,.944f},{-axle,.9475f},
        {-.91f,.936f},{-.45f,.887f},{.31f,.871f},{.83f,.906f},{axle,.941f},
        {1.595f,.94f},{1.85f,.927f},{nose,.874f}});
}

float shoulder(float x) {
    return section(x,{{tail,.862f},{-1.97f,.89f},{-axle,.901f},{-.83f,.873f},
        {-.26f,.807f},{.465f,.763f},{.95f,.766f},{axle,.781f},{1.62f,.748f},
        {1.897f,.665f},{2.138f,.556f},{nose,.538f}});
}

float spine(float x) {
    return section(x,{{tail,.901f},{-2.155f,.894f},{deck,.925f},{-1.55f,1.019f},
        {hoop,1.167f},{-.675f,1.211f},{-.39f,1.22f},{header,1.179f},
        {.374f,1.055f},{cowl,.789f},{1.334f,.761f},{1.81f,.687f},{lip,.598f},{nose,.539f}});
}

float halfTop(float x) {
    return section(x,{{tail,.504f},{hoop,.514f},{header,.572f},{cowl,.65f},
        {1.43f,.594f},{1.89f,.516f},{lip,.399f},{nose,.371f}});
}

V3 crown(float x,float v) {
    const float curve=section(x,{{tail,.004f},{deck,.015f},{hoop,.034f},{header,.036f},
        {cowl,.015f},{1.7f,.018f},{lip,.007f},{nose,.004f}});
    const float fold=smooth(cowl,1.32f,x)*smooth(lip,1.83f,x);
    return point(x,halfTop(x)*v,spine(x)-curve*v*v+fold*.013f*smooth(.59f,.96f,v));
}

V3 belt(float x) {
    if(x<deck) return point(x,halfTop(x)+.669f-halfTop(deck),spine(x)-.018f);
    if(x>cowl) {
        const float v=smooth(cowl,1.73f,x);
        return point(x,halfTop(x)+.042f+.037f*v,crown(x,1).z+.016f*v*smooth(nose,2.06f,x));
    }
    const float y=section(x,{{deck,.669f},{-1.4f,.717f},{hoop,.743f},{-.47f,.767f},
        {.28f,.769f},{.706f,.738f},{cowl,.692f}});
    const float z=section(x,{{deck,.907f},{-1.4f,.938f},{hoop,.932f},{-.47f,.884f},
        {.28f,.819f},{.706f,.792f},{cowl,.774f}});
    return point(x,y,z);
}

// The roof rail continues aft as a solid flying buttress. The shoulder duct sits outside it.
V3 flankTop(float x,float v) {
    const V3 a=crown(x,1), b=belt(x);
    V3 p=lerp(a,b,v);
    p.y+=v*(1-v)*.074f*smooth(deck,hoop,x)*smooth(cowl,.58f,x);
    p.z+=v*(1-v)*lerp(.014f,.104f,smooth(deck,hoop,x)*smooth(cowl,.42f,x));
    return p;
}

V3 wing(float x,float v) {
    const V3 a=belt(x);
    const float y=lerp(a.y,width(x),v);
    const float brow=.043f*smooth(1.01f,1.52f,x)*smooth(2.119f,1.893f,x);
    const float rise=.035f+.014f*smooth(-.62f,-1.08f,x)+brow;
    const float z=section(v,{{0,a.z},{.16f,a.z+.004f},{.48f,lerp(a.z,shoulder(x),.56f)+rise*.74f},
        {.68f,shoulder(x)+rise},{.88f,shoulder(x)+.68f*rise},{1,shoulder(x)}});
    return point(x,y,z);
}

V3 side(float x,float z) {
    const float t=sat((z-floorZ)/(shoulder(x)-floorZ));
    const float door=smooth(-.96f,-.68f,x)*smooth(.992f,.746f,x);
    const float end=smooth(tail,-1.88f,x)*smooth(nose,1.88f,x);
    const float tuck=section(t,{{0,.038f},{.09f,.009f},{.24f,.014f},{.65f,.002f},{1,0}});
    const float flute=section(z,{{floorZ,0},{.19f,.001f},{.26f,.044f},{.421f,.017f},
        {.526f,-.003f},{.735f,0}});
    const float depth=.055f*smooth(-.896f,-.67f,x)*smooth(.29f,-.57f,x)
        *smooth(.206f,.31f,z)*smooth(.535f,.46f,z);
    return point(x,width(x)-end*tuck-door*flute-depth,z);
}

void wheelhouse(Geo g,Mat paint,float hub) {
    const float inner=hub>0?.469f:.604f;
    const auto rim=[&](float t,float pad) {
        const float x=hub-arch*std::cos(Pi*t);
        return side(x,.37f+(.384f+pad)*std::sin(Pi*t)+pad*.21f);
    };
    const auto liner=[&](float t,float v) {
        V3 p=rim(t,0);
        p.y=lerp(p.y,inner,v);
        if(hub>0) p.z-=.15f*smooth(.674f,inner,p.y)*std::sin(Pi*t);
        return p;
    };
    skin(g,paint,32,2,[&](float u,float v){
        V3 p=rim(u,.014f*v);
        return p+out*(.001f*(1-v));
    },true);
    skin(g,paint,32,4,[&](float u,float v){
        const V3 p=rim(u,.014f);
        return side(p.x,lerp(p.z,shoulder(p.x),v));
    },true);
    skin(g,carbon,32,1,[&](float u,float v){return liner(u,v*.1f)+out*(.001f*(1-v));});
    skin(g,joint,32,2,[&](float u,float v){return liner(u,lerp(.1f,1.f,v));});
    for(int i=0;i<32;++i)
        g.tri({hub,inner,.37f},liner(i/32.f,1),liner((i+1)/32.f,1),joint);
    for(float d:{-1.f,1.f}) {
        const float x=hub+d*arch;
        skin(g,joint,6,1,[&](float u,float v){
            V3 p=side(x,lerp(floorZ,.37f,u));
            p.y=lerp(p.y,inner,v);
            return p;
        },d>0);
    }
    g.quad({hub-arch,inner,floorZ},{hub-arch,inner,.37f},{hub+arch,inner,.37f},{hub+arch,inner,floorZ},joint);
    skin(g,carbon,1,1,[&](float u,float v){return V3{hub+arch*(2*u-1),inner*v,floorZ};},true);
}

V3 face(bool front,float y,float z);

void bodywork(Geo g,Mat paint) {
    const auto strip=[&](float lo,float hi,int steps,bool wheel) {
        const auto at=[&](float t){return lerp(lo,hi,wheel?.5f-.5f*std::cos(Pi*t):t);};
        skin(g,paint,steps,8,[&](float u,float v){return wing(at(u),v);});
        if(wheel) return;
        skin(g,paint,steps,12,[&](float u,float v){
            const float x=at(u);
            return side(x,lerp(floorZ,shoulder(x),v));
        },true);
        skin(g,carbon,steps,(lo==tail || hi==nose)?13:2,[&](float u,float v){
            const V3 p=side(at(u),floorZ);
            const float y=v*p.y;
            float x=at(u);
            if(lo==tail) x+=(face(false,y,floorZ).x-tail)*smooth(hi,tail,x);
            if(hi==nose) x+=(face(true,y,floorZ).x-nose)*smooth(lo,nose,x);
            return V3{x,y,floorZ};
        },true);
    };
    strip(tail,-axle-arch,15,false);
    strip(-axle-arch,-axle+arch,32,true);
    strip(-axle+arch,axle-arch,39,false);
    strip(axle-arch,axle+arch,32,true);
    strip(axle+arch,nose,15,false);
    for(float hub:{-axle,axle}) wheelhouse(g,paint,hub);

    // The door crease runs down into the recessed duct ahead of the back wheel.
    const auto door=[](float u){
        const V3 p=bezier({-.778f,0,shoulder(-.778f)},{-.754f,0,.642f},{-.604f,0,.246f},{-.301f,0,.225f},u);
        return side(p.x,p.z)+out*.003f;
    };
    seam(g,18,door);
    seam(g,14,[&](float u){return side(lerp(-.301f,.615f,u),.225f)+out*.003f;});
    seam(g,12,[&](float u){return side(.615f+.042f*u-.047f*std::sin(Pi*u),lerp(.225f,shoulder(.657f),u))+out*.003f;});
    for(float x:{-.778f,.657f}) seam(g,8,[&](float u){return wing(x,u)+Up*.001f;});
    const auto scoop=[](float u,float v){
        const float z=lerp(.231f,.529f,u);
        const float x=lerp(-.344f,-.821f,u)+.045f*u*u*u*u+(.014f+.127f*u)*v;
        return side(x,z)+out*(.006f+.018f*(1-v)*u);
    };
    skin(g,shadow,15,4,scoop);
    skin(g,paint,15,4,[&](float u,float v){
        const V3 p=scoop(u,0), b=side(p.x-.075f-.021f*u,p.z);
        return lerp(p,b,v)+out*(.056f*v*(1-v));
    },true);
    skin(g,carbon,15,2,[&](float u,float v){return lerp(scoop(u,0),scoop(u,.17f),v)+out*.002f;});
    skin(g,paint,15,3,[&](float u,float v){
        const V3 p=scoop(u,1);
        return lerp(p,side(p.x+.34f,.183f+.315f*u),v)+out*(.057f*v*(1-v));
    });
    seam(g,7,[&](float u){return scoop(1,u);},.003f);
    skin(g,paint,26,4,[](float u,float v){
        const float x=lerp(-axle+arch,axle-arch,u);
        const V3 p=side(x,.133f+.062f*v);
        return p+out*(.015f+.017f*std::sin(Pi*v))*(smooth(0,.2f,u)*smooth(1,.85f,u));
    },true);
    g.tube(side(-.646f,.736f),side(-.646f,.736f)+out*.008f,.009f,enamel,8);
}

void canopy(Geo g,Mat paint) {
    const Mat window=glass(0x182432,.37f);
    const auto top=[&](float a,float b,int n,Mat m){
        skin(g,m,n,13,[&](float u,float v){return crown(lerp(a,b,u),v);});
    };
    top(tail,deck,9,paint);
    top(deck,hoop,16,window);
    top(hoop,header,17,paint);
    top(header,cowl,17,window);
    top(lip,nose,5,paint);
    const auto rail=[&](float a,float b,int n,float lo,float hi,Mat m){
        skin(g,m,n,5,[&](float u,float v){return flankTop(lerp(a,b,u),lerp(lo,hi,v));});
    };
    rail(tail,deck,9,0,1,paint);
    rail(deck,hoop,16,0,1,paint);
    rail(hoop,header,17,0,.115f,paint);
    rail(header,.84f,16,0,.115f,paint);
    rail(hoop,header,17,.115f,1,window);
    rail(header,.84f,16,.115f,1,window);
    rail(.84f,cowl,4,0,1,paint);
    rail(cowl,lip,24,0,1,paint);
    rail(lip,nose,5,0,1,paint);
    for(float x:{deck,hoop,header,cowl}) seam(g,13,[&](float u){return crown(x,u);},.006f);
    for(float x:{hoop,.84f}) seam(g,7,[&](float u){return flankTop(x,lerp(.115f,1.f,u));},.009f);
    for(bool front:{true,false}) seam(g,17,[&](float u){return crown(front?lerp(header,cowl,u):lerp(deck,hoop,u),1);},.006f);
    for(float v:{.115f,1.f}) seam(g,26,[&](float u){return flankTop(lerp(hoop,.84f,u),v);},.005f);
    seam(g,14,[&](float u){return crown(-2.194f,u)+Up*.001f;});
    seam(g,9,[&](float u){return crown(lerp(tail,deck,u),1);});
    skin(g,paint,6,13,[](float u,float v){
        return crown(lerp(tail,-2.194f,u),v)+Up*(.013f*(1-u));
    });
    skin(g,paint,13,1,[](float u,float v){return crown(tail,u)+Up*(.013f*v);},true);
    skin(g,paint,6,1,[](float u,float v){return crown(lerp(tail,-2.194f,u),1)+Up*(.013f*(1-u)*v);},true);

    // Trim the luggage shelf below the transparent backlight.
    skin(g,joint,6,6,[](float u,float v){
        return V3{lerp(-1.978f,-.733f,u),.654f*v,.819f+.058f*u-.043f*v*v};
    });
    skin(g,carbon,6,1,[](float u,float v){
        return V3{-.733f,.654f*u,lerp(.338f,.877f-.043f*u*u,v)};
    });
    for(int i=0;i<5;++i) {
        const float x=-1.72f+.028f*i;
        g.beam({x,.091f,.844f},{x,.415f,.831f},.015f,.015f,carbon);
    }

    // A raised lip curls around the radiator opening behind the quarter window.
    const auto duct=[](float u,float v){
        const float x=lerp(-1.446f,-.856f,u);
        const float t=std::sin(Pi*u);
        const float a=.91f-.66f*t, b=.94f+.18f*t;
        const float f=lerp(a,b,v);
        V3 p=f<=1?flankTop(x,f):wing(x,(f-1)*3.25f);
        return p+V3{0,.007f,.006f};
    };
    skin(g,enamel,16,6,duct);
    skin(g,shadow,10,4,[&](float u,float v){
        return duct(.5f+.48f*u,.31f+.65f*v)+V3{0,.007f,.004f};
    });
    const auto scoop=[&](float u,float v){
        const V3 a=duct(.13f+.68f*u,1), b=duct(.44f+.37f*u,.36f);
        const float h=std::sin(Pi*v);
        return lerp(a,b,v)+V3{-.048f*h,.082f*h+.043f*v,.028f*h}*std::sin(Pi*u);
    };
    skin(g,paint,12,7,scoop,true);
    skin(g,carbon,12,1,[&](float u,float v){
        return scoop(u,1)-V3{0,.015f,.013f}*v;
    });
    seam(g,7,[&](float u){return scoop(1,u);},.004f,enamel);
}

void mirror(Geo g,Mat paint) {
    const V3 base=wing(.454f,.37f), foot{.344f,.899f,.898f};
    g.cone(base-Up*.016f,foot,.031f,.024f,paint,10);
    g.cone(foot,foot+V3{-.025f,.041f,.031f},.023f,.033f,enamel,10);
    const auto housing=[](float u,float v){
        const float angle=Tau*v;
        const float y=std::cos(angle), z=std::sin(angle);
        const float r=.13f+.87f*std::sin(.5f*Pi*u);
        return V3{.454f-.167f*u-.032f*y*r,.961f+.102f*r*y,
            .944f+r*(.062f*z-.009f*y-.012f*y*z)};
    };
    skin(g,paint,7,18,housing);
    skin(g,enamel,18,1,[&](float u,float v){
        return lerp(housing(1,u),V3{.287f,.961f,.944f},.15f*v)-ahead*(.006f*v);
    },true);
    for(int i=0;i<18;++i) {
        const auto edge=[&](int n){return lerp(housing(1,n/18.f),V3{.287f,.961f,.944f},.15f)-ahead*.006f;};
        g.tri({.28f,.961f,.944f},edge(i+1),edge(i),glass(0x778797));
        g.tri({.458f,.961f,.944f},housing(0,i/18.f),housing(0,(i+1)/18.f),paint);
    }
}

// Clip both families of wires at the edge of the opening in its own coordinates.
template<class SurfaceAt>
void lattice(Geo g,int cols,int rows,SurfaceAt at,Mat metal,float gauge,bool reverse) {
    for(int sign:{-1,1}) {
        for(int i=1-rows;i<cols;++i) {
            const float start=float(std::max(0,-i)), end=float(std::min(rows,cols-i));
            skin(g,metal,std::max(1,int(end-start)/2),1,[&](float u,float v){
                const float y=lerp(start,end,u), x=sat((i+y+gauge*(v-.5f))/cols);
                return at(sign>0?x:1-x,y/rows);
            },(sign>0)!=reverse);
        }
    }
}

V3 lid(float u,float v) {return crown(lerp(cowl,lip,u),v);}

void bonnet(Geo g,Mat paint) {
    const auto underside=[](float u,float v){return lid(u,v)-Up*(.023f+.009f*std::sin(Pi*u));};
    skin(g,paint,24,14,lid);
    skin(g,carbon,16,8,underside,true);
    for(float t:{0.f,1.f}) {
        skin(g,joint,14,1,[&](float u,float v){return lerp(lid(t,u),underside(t,u),v);},t>0);
        seam(g,14,[&](float u){return lid(t,u);});
    }
    skin(g,joint,24,1,[&](float u,float v){return lerp(lid(u,1),underside(u,1),v);});
    seam(g,24,[](float u){return lid(u,1);});
    for(float k:{.12f,.86f}) seam(g,12,[&](float t){return underside(.06f+.88f*t,lerp(k,.47f,t));},.009f,graphite);
    const auto vent=[](float u,float v) {
        const float span=section(u,{{0,.017f},{.08f,.086f},{.42f,.116f},{.8f,.097f},{1,.015f}});
        const float x=1.13f+.304f*u-.042f*v;
        return crown(x,(.274f+.031f*u+span*v)/halfTop(x))+Up*.004f;
    };
    skin(g,shadow,10,5,vent);
    for(float v:{0.f,1.f}) seam(g,10,[&](float u){return vent(u,v);},.004f,carbon);
    lattice(g,12,5,[&](float u,float v){return vent(u,v)+Up*.0015f;},graphite,.1f,false);
}

void engineBay(Geo g) {
    const auto bay=[](float u,float v){
        return V3{lerp(.871f,2.056f,u),.432f*v,.445f-.063f*u};
    };
    skin(g,shadow,2,2,bay);
    for(float end:{0.f,1.f}) {
        skin(g,carbon,14,3,[&](float u,float v){return lerp(lid(end,u),bay(end,u),v);},end==0);
        seam(g,14,[&](float u){return lid(end,u)-Up*.019f;},.009f);
    }
    skin(g,carbon,24,4,[&](float u,float v){
        V3 p=lerp(lid(u,1),bay(u,1),v);
        p.y=lerp(lid(u,1).y,.432f,lerp(v,smooth(0,.27f,v),smooth(0,.12f,u)*smooth(1,.85f,u)));
        return p;
    },true);
    seam(g,24,[](float u){return lid(u,1)-Up*.017f;},.008f);
    g.ellipsoid({1.179f,.131f,.574f},{.32f,.125f,.123f},carbon,14,7);
    g.beam({.928f,.32f,.55f},{1.481f,.32f,.55f},.14f,.129f,graphite);
    for(int i=0;i<5;++i) {
        const float x=.991f+.097f*i;
        g.tube({x,.112f,.653f},{x,.291f,.608f},.039f,alloy,9);
        g.tube({x,.291f,.608f},{x,.321f,.555f},.039f,graphite,9);
        g.tube({x,.332f,.61f},{x,.332f,.625f},.018f,joint,8);
    }
    g.cone({1.359f,.135f,.566f},{1.75f,.176f,.535f},.094f,.071f,enamel,12);
    for(int i=0;i<5;++i) g.torus({1.563f+i*.027f,.162f,.547f},ahead,.079f,.005f,graphite,10,4);
    g.beam({1.761f,.014f,.491f},{1.761f,.383f,.491f},.206f,.117f,carbon);
    for(int i=0;i<8;++i) {
        const float y=.05f+.041f*i;
        g.beam({1.684f,y,.553f},{1.844f,y,.553f},.013f,.01f,graphite);
    }
    g.beam({1.979f,0,.506f},{1.979f,.419f,.506f},.073f,.041f,graphite);
    g.tube({1.979f,.354f,.522f},{1.979f,.354f,.534f},.016f,chrome,6);
}

// The plate pocket, bumper roll and radiator exits share the same transverse surface.
V3 face(bool front,float y,float z) {
    const float end=front?nose:tail;
    V3 p=point(end,y,z);
    const float w=smooth(width(end),width(end)-.088f,y);
    if(front) {
        p.x-=w*section(z,{{floorZ,.018f},{.198f,.038f},{.416f,0},{.498f,.006f},{.53f,0}});
    } else {
        const float pocket=smooth(.526f,.565f,z)*smooth(.763f,.726f,z)*smooth(.371f,.325f,y);
        const float roll=section(z,{{floorZ,.136f},{.35f,.042f},{.466f,0},{.733f,.008f},{.861f,0}});
        p.x+=w*(roll+.073f*pocket);
    }
    return p;
}

// Build the painted lands and deep returns separately so the grilles are actual openings.
template<class Bounds>
void grille(Geo g,bool front,Bounds span,int nx,int ny,int cols,int rows,float depth) {
    const V3 inward=front?-ahead:ahead;
    const auto sample=[&](float u,float v,float t) {
        const V3 b=span(v);
        return face(front,lerp(b.x,b.y,u),b.z)+inward*(depth*t);
    };
    skin(g,shadow,nx,ny,[&](float u,float v){return sample(u,v,1);},!front);
    for(float k:{0.f,1.f}) {
        if(k>0 || span(.5f).x>0)
            skin(g,carbon,ny,2,[&](float u,float v){return sample(k,u,v);},front==(k==0));
        skin(g,carbon,nx,2,[&](float u,float v){return sample(u,k,v);},front==(k>0));
    }
    lattice(g,cols,rows,[&](float u,float v){return sample(u,v,.68f);},graphite,front?.075f:.114f,!front);
}

V3 lowerInlet(float t) {
    return {0,section(t,{{0,.446f},{.095f,.509f},{.236f,.518f},{.85f,.46f},{1,.429f}}),lerp(.179f,.424f,t)};
}

V3 outerInlet(float t) {
    const float y=section(t,{{0,.779f},{.09f,.738f},{.705f,.616f},{.854f,.619f},{1,.771f}});
    const float outer=section(t,{{0,.807f},{.09f,.827f},{.926f,.836f},{1,.833f}});
    return {y,outer,lerp(.179f,.424f,t)};
}

V3 extractor(float t) {
    const float y=section(t,{{0,.741f},{.08f,.666f},{.36f,.602f},{1,.502f}});
    const float outer=section(t,{{0,.852f},{.063f,.87f},{.94f,.859f},{1,.848f}});
    return {y,outer,lerp(.437f,.765f,t)};
}

V3 apron(float t) {
    return {0,section(t,{{0,.804f},{.24f,.793f},{.82f,.762f},{1,.719f}}),lerp(.147f,.355f,t)};
}

void fascia(Geo g,Mat paint,bool front) {
    const float x=front?nose:tail;
    const auto band=[&](float a,float b,int n){
        skin(g,paint,26,n,[&](float u,float v){return face(front,width(x)*u,lerp(a,b,v));},!front);
    };
    const auto land=[&](auto span,int n){
        skin(g,paint,n,12,[&](float u,float v){
            const V3 b=span(v);
            return face(front,lerp(b.x,b.y,u),b.z);
        },!front);
    };
    if(front) {
        band(floorZ,.179f,3);
        grille(g,true,lowerInlet,13,12,20,10,.067f);
        grille(g,true,outerInlet,7,12,9,11,.041f);
        land([](float v){return V3{lowerInlet(v).y,outerInlet(v).x,outerInlet(v).z};},9);
        land([&](float v){return V3{outerInlet(v).y,width(x),outerInlet(v).z};},3);
        band(.424f,.53f,6);
    } else {
        band(floorZ,.147f,1);
        grille(g,false,apron,24,12,28,7,.052f);
        land([&](float v){return V3{apron(v).y,width(x),apron(v).z};},6);
        band(.355f,.437f,4);
        grille(g,false,extractor,11,12,9,12,.027f);
        land([](float v){return V3{0,extractor(v).x,extractor(v).z};},24);
        land([&](float v){return V3{extractor(v).y,width(x),extractor(v).z};},4);
        band(.765f,.858f,4);
    }
    const auto join=[&](auto edge,int n){
        skin(g,paint,n,2,[&](float u,float v){
            const V3 p=edge(u);
            return lerp(face(front,p.y,front?.53f:.858f),p,v);
        },!front);
    };
    join([&](float u){return crown(x,u);},13);
    join([&](float u){return flankTop(x,u);},5);
    join([&](float u){return wing(x,u);},8);
}

void headlights(Geo g,const Spec& s) {
    // The long inner point of the clear cover meets the lower edge of the hood.
    const auto cover=[](float u,float v){
        const float x=lerp(2.237f-.051f*u,2.228f-.367f*u,v);
        const float y=lerp(.459f+.38f*u,.459f+.274f*u,v)+.019f*u*std::sin(Pi*v);
        const float w=(y-belt(x).y)/(width(x)-belt(x).y);
        return wing(x,sat(w))+Up*(.007f+.012f*std::sin(Pi*v)*u);
    };
    skin(g,glass(0x263444),16,8,cover);
    for(float v:{0.f,1.f}) seam(g,16,[&](float u){return cover(u,v);},.0045f,enamel);
    seam(g,8,[&](float v){return cover(1,v);},.004f,alloy);
    Geo optic=g.local(s.head,.24f,.72f);
    optic.cone({-.04f,0,0},{.008f,0,0},.079f,.068f,enamel,18);
    optic.cone({.008f,0,0},{.014f,0,0},.065f,.054f,chrome,18);
    optic.torus({.014f,0,0},ahead,.049f,.006f,graphite,18,5);
    optic.ellipsoid({.012f,0,0},{.014f,.045f,.045f},glass(0x34516c),16,5);
    optic.ellipsoid({.021f,0,0},{.012f,.032f,.032f},lit(0xdfedff,5),14,5);
    for(int i=0;i<3;++i) {
        const float a=.124f+.128f*i;
        const auto reflector=[&](float u,float v){
            const float bowl=std::sin(Pi*u)*std::sin(Pi*v);
            return cover(a+.119f*u,.108f+.652f*v)+Up*(.012f-.008f*bowl);
        };
        skin(g,i==2?chrome:alloy,4,4,reflector);
        skin(g,lit(0xf9f1db,2.8f),4,1,[&](float u,float v){return reflector(u,.41f+.17f*v)+Up*.002f;});
    }
    seam(g,12,[&](float u){return cover(.14f+.83f*u,.83f)+Up*.003f;},.0031f,chrome);
    const auto amber=[](float u,float v){
        const float x=lerp(1.792f,1.994f,u);
        return side(x,.472f+.032f*v+.009f*u)+out*.004f;
    };
    skin(g,marker,8,2,amber,true);
    seam(g,8,[&](float u){return amber(u,.58f)+out*.002f;},.002f,lit(0xff9f20,1.7f));
    // Narrow intake slit below the hood and the turned-up edges of the front tray.
    skin(g,shadow,14,3,[](float u,float v){return crown(lerp(lip,lip+.047f,v),u)+Up*.003f;},true);
    const auto chin=[](float u,float v){
        const float y=.857f*u, h=smooth(.483f,.598f,y)*smooth(.857f,.726f,y);
        return face(true,y,floorZ)+V3{.012f-.136f*v+.04f*h,0,.006f+.032f*h-.01f*v};
    };
    skin(g,carbon,22,3,chin);
    skin(g,graphite,22,1,[&](float u,float v){return chin(u,0)-Up*(.012f*v);},true);
}

V3 tailLens(float u,float v) {
    const float y=lerp(.512f-.034f*v,.847f,u);
    const float z=.764f+.082f*v+.009f*u-.006f*std::sin(Pi*u);
    return face(false,y,z)-ahead*(.006f+.004f*std::sin(Pi*u));
}

V3 backup(float u,float v) {
    const float y=lerp(.462f-.051f*v,.582f,u);
    return V3{-2.193f+.026f*u+.007f*(1-v),y,.273f+.061f*v};
}

V3 centerLens(float u,float v) {
    return face(false,u*.265f,.866f+.012f*v)-ahead*.002f;
}

void tailDetails(Geo g) {
    skin(g,enamel,13,4,tailLens,true);
    const auto inset=[](float u,float v){return tailLens(u,v)-ahead*.003f;};
    skin(g,garnet,12,3,[&](float u,float v){return inset(.018f+.797f*u,.285f+.67f*v);},true);
    skin(g,alloy,8,2,[&](float u,float v){return inset(.05f+.706f*u,.096f+.174f*v);},true);
    skin(g,marker,4,3,[&](float u,float v){return inset(.83f+.117f*u,.124f+.757f*v);},true);
    for(int i=0;i<4;++i) {
        const float u=.846f+.03f*i;
        g.tube(inset(u,.17f),inset(u,.848f),.0028f,graphite,4,false);
    }
    // The red return tapers to a hairline on the side of each rear quarter.
    const auto wrap=[](float u,float v){
        const V3 a=tailLens(1,v);
        const V3 edge=side(tail,a.z)+out*.004f;
        if(u<.2f) {
            const float t=u*5;
            return lerp(a,edge,t)-ahead*(.028f*t*(1-t));
        }
        const float t=(u-.2f)*1.25f;
        return side(lerp(tail,-1.813f,t),lerp(a.z,.841f+.006f*v,t))+out*.004f;
    };
    skin(g,garnet,15,4,wrap,true);
    seam(g,12,[&](float t){return wrap(t,.88f)+out*.002f;},.004f,lit(0xde1614,1.6f));
    seam(g,10,[&](float u){return centerLens(u,.5f)+ahead*.009f;},.008f,garnet);
    // Recessed trapezoidal outlet interrupting the diamond screen.
    const auto port=[](float u,float v){
        const float y=lerp(.591f-.043f*v,.678f-.005f*v,u);
        return face(false,y,.581f+.108f*v)-ahead*.003f;
    };
    skin(g,shadow,5,3,port,true);
    for(float k:{0.f,1.f}) {
        seam(g,4,[&](float t){return port(t,k);},.006f,graphite);
        seam(g,4,[&](float t){return port(k,t);},.006f,graphite);
        seam(g,4,[&](float t){return backup(t,k);},.007f,chrome);
        seam(g,4,[&](float t){return backup(k,t);},.006f,graphite);
    }
    skin(g,enamel,5,2,backup,true);
    seam(g,13,[&](float u){return face(false,.602f*u,.526f-.012f*u)+ahead*.001f;},.002f);
    seam(g,8,[&](float u){return side(lerp(tail,-1.684f,u),.516f)+out*.001f;},.002f);
}

void exhaust(Geo g,V3 p,float bore) {
    g.cone(p+ahead*.121f,p+ahead*.018f,bore+.017f,bore+.006f,graphite,18,false);
    g.cone(p+ahead*.018f,p,bore+.006f,bore+.005f,alloy,18,false);
    g.torus(p,ahead,bore+.0025f,.0025f,chrome,20,5);
    g.cone(p+ahead*.011f,p,bore-.002f,bore,graphite,18,false);
    g.tube(p+ahead*.011f,p+ahead*.032f,bore-.002f,shadow,16);
}

void diffuser(Geo g,const Spec& s) {
    const auto shield=[](float u,float v){
        const float y=section(v,{{0,.061f},{.33f,.094f},{.76f,.161f},{.92f,.164f},{1,.129f}});
        const float z=lerp(.131f,.381f,v);
        return V3{-.006f*u*u-2.223f+.011f*(1-v),u*y,z};
    };
    skin(g,carbon,7,12,shield,true);
    skin(g,graphite,12,1,[&](float u,float v){return shield(1,u)+ahead*(.094f*v);},false);
    seam(g,12,[&](float u){return shield(1,u);},.004f,alloy);
    seam(g,6,[&](float u){return shield(u,1);},.006f,graphite);
    exhaust(g,s.tailpipe,s.outlet);
    const auto tray=[](float u,float v) {
        const float y=lerp(.057f,.798f,u);
        const float turn=smooth(.426f,.553f,y);
        return V3{-2.199f+.155f*y*y+.39f*v,y,lerp(.227f-.041f*turn,.126f,v)};
    };
    skin(g,carbon,17,4,tray,true);
    skin(g,graphite,17,1,[&](float u,float v){return tray(u,0)-Up*(.017f*v);});
    seam(g,17,[&](float u){return tray(u,0);},.004f,alloy);
    for(float u:{.069f,.592f}) {
        const auto fin=[&](float t,float v){
            return tray(u,t)-Up*((.113f-.102f*t)*v)+ahead*(.042f*v);
        };
        for(float d:{-.006f,.006f})
            skin(g,carbon,5,1,[&](float t,float v){return fin(t,v)+out*d;},d<0);
        seam(g,5,[&](float t){return fin(t,0);},.007f,graphite);
        seam(g,5,[&](float t){return fin(t,1);},.006f,graphite);
        g.beam(fin(0,0),fin(0,1),.012f,.012f,graphite);
    }
}

} // namespace

void lfa(Geo g,const Spec& s,Mesh* hood) {
    const Mat paint=lacquer(s.color);
    Mesh body,panel;
    Geo half{body};
    bodywork(half,paint);
    canopy(half,paint);
    mirror(half,paint);
    fascia(half,paint,true);
    fascia(half,paint,false);
    headlights(half,s);
    tailDetails(half);
    diffuser(half,s);
    if(hood) engineBay(half);
    bonnet({panel},paint);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    exhaust(g,{s.tailpipe.x,0,.209f},s.outlet);
    const auto fuel=[](float t){
        const float a=std::cos(Tau*t), b=std::sin(Tau*t);
        const float x=-1.029f+.119f*a*(1+.25f*b*b);
        V3 p=side(x,.797f+.077f*b*(1+.25f*a*a));
        p.y=-p.y-.002f;
        return p;
    };
    seam(g,24,fuel,.002f);
}

void lfaLamps(Geo g,Mat brake,bool reversing) {
    for(float d:{-1.f,1.f}) {
        const auto reflect=[&](V3 p){return V3{p.x,d*p.y,p.z};};
        const auto fill=[&](auto path,Mat m){
            const float a=d>0?0.f:1.f, b=1-a;
            g.quad(reflect(path(a,0)),reflect(path(a,1)),reflect(path(b,1)),reflect(path(b,0)),m);
        };
        for(int i=0;i<9;++i) for(int row=0;row<2;++row) {
            const auto cell=[&](float u,float v){
                return tailLens(.056f+.082f*i+.071f*u,.362f+row*.282f+.234f*v)-ahead*.006f;
            };
            fill(cell,brake);
        }
        for(int i=0;i<5;++i) fill([&](float u,float v){
            return centerLens((i+u)*.2f,v);
        },brake);
        fill([](float u,float v){return backup(.058f+.88f*u,.095f+.81f*v)-ahead*.003f;},
            reversing?lit(0xfff5e2,6):steel(0x776a68,.23f));
    }
}

} // namespace night

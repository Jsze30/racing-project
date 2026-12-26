#include "NSCoachwork.h"

namespace night {
namespace {

constexpr Mat carbon{0x20262a,.26f,.46f}, edge{0x353e44,.24f,.56f};
constexpr Mat joint=rubber(0x090b0c), dark{0x060809,.8f}, lining=rubber(0x16191b);
constexpr Mat nickel=steel(0xc4ced1,.21f), smoked{0x0a151c,.125f,.51f};
constexpr Mat copper{0xff731b,.21f,.26f}, redLens{0x740814,.16f,.32f};
constexpr V3 side{0,1,0}, ahead{1,0,0};
constexpr float tail=-2.410f, nose=2.383f, axle=1.35f, cut=.402f;
constexpr float hoop=-.50f, post=.47f, hinge=.86f, latch=2.23f, sill=.124f;

// Sweep the two ends round without bending the wheel openings.
V3 station(float x,float y,float z) {
    const float back=smooth(-1.76f,tail,x)*(.29f*y*y+.062f*smooth(.72f,.92f,y));
    const float front=smooth(1.76f,nose,x)*(.35f*y*y+.051f*smooth(.79f,.96f,y));
    return {x+back-front,y,z};
}

float breadth(float x) {
    return section(x,{{tail,.884f},{-2.08f,.97f},{-1.78f,1.005f},{-axle,1.015f},
        {-.95f,1.004f},{-.59f,.958f},{.08f,.905f},{.68f,.928f},{.95f,.973f},
        {axle,.994f},{1.78f,.985f},{2.13f,.955f},{nose,.895f}});
}

float shoulder(float x) {
    return section(x,{{tail,.604f},{-2.24f,.707f},{-1.93f,.787f},{-axle,.814f},
        {-.91f,.787f},{-.23f,.709f},{.39f,.670f},{.8f,.687f},{axle,.767f},
        {1.67f,.731f},{1.95f,.639f},{2.21f,.5f},{nose,.404f}});
}

template<class Path>
void seam(Geo g,Mat finish,int count,Path path,float r=.003f) {
    V3 a=path(0.f);
    for(int i=1;i<=count;++i) {
        const V3 b=path(float(i)/count);
        g.tube(a,b,r,finish,4,false);
        a=b;
    }
}

V3 windscreen(float u,float v) {
    const float sweep=v*v*v*v;
    const float x=lerp(.951f-.481f*sweep,.205f-.229f*sweep,u)+.092f*u*(1-u);
    const float y=v*(lerp(.77f,.592f,u)+.051f*u*(1-u));
    const float z=lerp(.746f-.019f*v*v,1.154f-.048f*v*v,u)+.104f*u*(1-u);
    return {x,y,z};
}

V3 roof(float u,float v) {
    const V3 rear{hoop,.569f*v,1.167f-.056f*v*v};
    return lerp(rear,windscreen(1,v),u)+Up*(.078f*u*(1-u));
}

V3 window(float u,float v) {
    const V3 bottom{lerp(hoop,post,u),.769f+.016f*std::sin(Pi*u)+.001f*u,
                    .727f+.121f*(1-u)*(1-u)};
    const V3 corner=lerp(windscreen(0,1),windscreen(1,1),v);
    return lerp(bottom,roof(u,1),v)+(windscreen(v,1)-corner)*u+side*(.083f*v*(1-v)*(1-u));
}

float lidWidth(float x) {
    return section(x,{{hinge,.555f},{1.42f,.531f},{1.95f,.43f},{2.16f,.343f},{latch,.227f},{nose,.209f}});
}

V3 bonnet(float x,float v) {
    const float t=sat((latch-x)/(latch-hinge));
    const float center=section(x,{{hinge,.743f},{1.26f,.685f},{1.68f,.596f},{2.04f,.49f},
                                  {latch,.421f},{nose,.347f}});
    const float fold=.024f*smooth(.68f,1,v)*smooth(nose,1.71f,x)*smooth(hinge,1.45f,x);
    return station(x+.155f*t*t*(1-v*v*v*v),v*lidWidth(x),center-.015f*v*v+fold);
}

V3 deck(float x,float v) {
    const float width=section(x,{{tail,.31f},{-2.18f,.325f},{-1.6f,.374f},{-1.f,.448f},{hoop,.569f}});
    const float center=section(x,{{tail,.665f},{-2.165f,.729f},{-1.96f,.765f},{-1.55f,.869f},
                                  {-1.02f,1.019f},{-.70f,1.139f},{hoop,1.167f}});
    return station(x,width*v,center-(.014f+.042f*smooth(-1.28f,hoop,x))*v*v);
}

V3 root(float x,bool rear) {
    if(rear) return deck(x,1);
    if(x<=post) return window((x-hoop)/(post-hoop),0);
    if(x<hinge) {
        const float u=(x-post)/(hinge-post);
        if(u<.94f) return windscreen(0,lerp(1.f,.555f/.77f,u/.94f));
        return lerp(windscreen(0,.555f/.77f),bonnet(hinge,1),(u-.94f)/.06f);
    }
    return bonnet(x,1);
}

// Two sharp folds flank the frunk. A valley runs between each sail and rear haunch.
V3 fender(float x,float v,bool rear=false) {
    const V3 a=root(x,rear);
    const float y=lerp(a.y,breadth(x),v), z=shoulder(x);
    const float rise=smooth(post,1.25f,x)*smooth(nose,1.84f,x);
    const float sail=rear?smooth(-1.65f,hoop,x):0;
    const float arc=.037f+.014f*rise+.014f*smooth(-1.77f,tail,x);
    const float h=section(v,{{0,a.z},{.18f,lerp(a.z,z,.12f)+.029f*rise-.013f*sail},
        {.39f,lerp(a.z,z,.46f)+.029f+.026f*rise-.062f*sail},{.66f,z+arc+.009f+.06f*sail},
        {.88f,z+.69f*arc},{1,z}});
    V3 p=station(x,y,h);
    // The outer quarter of the panoramic screen curls across the fender root.
    if(!rear && x>post && x<hinge) p.x+=(a.x-x)*(1-v)*(1-v);
    return p;
}

void frontLid(Geo panel,Geo body,Mat paint,bool detachable) {
    const auto top=[](float u,float v){return bonnet(lerp(hinge,latch,u),v);};
    const auto back=[&](float u,float v){return top(u,v)-Up*(.021f+.014f*std::sin(Pi*u)*(1-v*v));};
    skin(panel,paint,28,13,top);
    skin(panel,carbon,14,7,back,true);
    const auto rim=[&](float u,float v){return top(u,v)-Up*.023f;};
    const auto basin=[](float u,float v){return V3{lerp(1.24f,2.045f,u),v*(.368f-.173f*u*u),.348f-.042f*u};};
    for(float end:{0.f,1.f}) {
        skin(panel,joint,13,1,[&](float u,float v){return lerp(top(end,u),back(end,u),v);},end>0);
        seam(panel,joint,13,[&](float u){return top(end,u);});
        if(detachable) skin(body,lining,13,3,[&](float u,float v){return lerp(rim(end,u),basin(end,u),v);},end==0);
    }
    skin(panel,joint,28,1,[&](float u,float v){return lerp(top(u,1),back(u,1),v);});
    seam(panel,joint,28,[&](float u){return top(u,1);});
    seam(panel,copper,20,[&](float u){return top(u,0)+Up*.001f;},.004f);
    if(!detachable) return;
    skin(body,lining,28,3,[&](float u,float v){return lerp(rim(u,1),basin(u,1),v);},true);
    skin(body,dark,6,4,basin);
    for(int i=0;i<5;++i) {
        const float t=.13f+.16f*i;
        body.tube(basin(.06f,t),basin(.94f,t),.007f,lining,6);
    }
    body.beam({1.053f,.36f,.702f},{1.213f,.347f,.638f},.025f,.026f,edge);
    body.tube({1.073f,.334f,.69f},{1.073f,.401f,.69f},.013f,nickel,8);
}

V3 flank(float x,float z) {
    const float h=sat((z-sill)/(shoulder(x)-sill));
    const float waist=smooth(-1.13f,-.53f,x)*smooth(1.18f,.67f,x);
    const float inset=section(h,{{0,.042f},{.115f,.024f},{.27f,.017f},{.68f,.006f},{.89f,0},{1,0}});
    const float hollow=section(h,{{0,.02f},{.16f,.067f},{.37f,.092f},{.61f,.061f},{.73f,.077f},{1,0}});
    return station(x,breadth(x)-inset-waist*hollow,z);
}

void wheelWell(Geo g,Mat paint,bool front) {
    const float center=front?axle:-axle, spring=front?.375f:.398f, inner=front?.442f:.634f;
    const auto arch=[&](float u){
        const float x=center-cut*std::cos(Pi*u);
        return flank(x,spring+.365f*std::sin(Pi*u));
    };
    skin(g,paint,32,4,[&](float u,float v){
        const V3 a=arch(u);
        return flank(a.x,lerp(a.z,shoulder(a.x),v));
    },true);
    const auto liner=[&](V3 a,float v) {
        a.y=lerp(a.y,inner,v);
        if(front) a.z-=(a.z-spring)*.48f*smooth(.693f,inner,a.y);
        return a;
    };
    skin(g,carbon,32,1,[&](float u,float v){return liner(arch(u),.078f*v);});
    skin(g,lining,32,front?6:1,[&](float u,float v){return liner(arch(u),lerp(.078f,1.f,v));});
    const V3 hub{center,inner,spring};
    for(int i=0;i<32;++i) g.tri(hub,liner(arch(i/32.f),1),liner(arch((i+1)/32.f),1),lining);
    g.quad({center-cut,inner,sill},{center-cut,inner,spring},{center+cut,inner,spring},{center+cut,inner,sill},lining);
    for(float d:{-1.f,1.f}) {
        skin(g,lining,5,1,[&](float u,float v){return liner(flank(center+d*cut,lerp(sill,spring,u)),v);},d>0);
    }
    skin(g,carbon,1,1,[&](float u,float v){return V3{center+cut*(2*u-1),v*inner,sill};},true);
}

// C-shaped passage from the door skin to the intercooler, with a suspended knife in its throat.
void doors(Geo g,Mat paint) {
    constexpr float lo=cut-axle, hi=axle-cut;
    const auto upper=[](float x){
        return section(x,{{lo,.652f},{-.796f,.654f},{-.415f,.563f},{.21f,.483f},{.69f,.506f},{hi,.532f}});
    };
    const auto lower=[](float x){
        return section(x,{{lo,.642f},{-.795f,.565f},{-.491f,.287f},{-.229f,.246f},{.628f,.19f},{.81f,.237f},{hi,.516f}});
    };
    const auto cove=[&](float x,float v){
        const float z=lerp(lower(x),upper(x),v);
        const float depth=.103f*smooth(lo,-.616f,x)*smooth(.393f,-.339f,x);
        return flank(x,z)-side*(depth*std::sin(Pi*v));
    };
    const auto band=[&](float a,float b,int count,Mat finish){
        const auto at=[&](float u){return lerp(a,b,u);};
        skin(g,paint,count,5,[&](float u,float v){
            const float x=at(u);
            return flank(x,lerp(upper(x),shoulder(x),v));
        },true);
        skin(g,finish,count,6,[&](float u,float v){return cove(at(u),v);},true);
        skin(g,paint,count,4,[&](float u,float v){
            const float x=at(u);
            return flank(x,lerp(sill,lower(x),v));
        },true);
        skin(g,carbon,count,1,[&](float u,float v){
            const float x=at(u);
            return cove(x,0)+V3{0,.003f,-.011f*v};
        });
    };
    band(lo,-.316f,18,dark);
    band(-.316f,hi,26,paint);
    const auto blade=[&](float u,float v){
        const float x=lerp(-.728f,.435f,u);
        const float z=upper(x)-.116f*smooth(.95f,.15f,u)+.012f*v;
        return flank(x,z)+side*((.024f-.053f*v)*std::sin(Pi*u)+.003f);
    };
    skin(g,paint,18,3,blade,true);
    seam(g,edge,18,[&](float u){return blade(u,0);},.006f);
    for(int i=0;i<4;++i){
        const float x=-.571f+.045f*i;
        g.beam(cove(x,.11f)+side*.012f,cove(x-.073f,.88f)+side*.012f,.009f,.016f,carbon);
    }
    seam(g,joint,8,[](float u){return fender(lerp(hoop+.097f,-.425f,u),u);});
    seam(g,joint,15,[&](float u){
        const V3 p=bezier({-.425f,0,shoulder(-.425f)},{-.516f,0,.633f},{-.35f,0,.334f},cove(-.12f,.157f),u);
        return p.z>upper(p.x)?flank(p.x,p.z):cove(p.x,sat((p.z-lower(p.x))/(upper(p.x)-lower(p.x))));
    });
    seam(g,joint,18,[&](float u){
        const float x=lerp(-.12f,.57f,u);
        return cove(x,.157f-.056f*u);
    });
    seam(g,joint,16,[&](float u){
        const V3 p=bezier(cove(.57f,.101f),{.77f,0,.225f},{.747f,0,.618f},{.863f,0,shoulder(.863f)},u);
        return flank(p.x,p.z);
    });
    seam(g,joint,10,[](float u){return fender(lerp(.863f,post,u),1-u);});
    const auto rocker=[](float u,float v){
        const float x=lerp(lo,hi,u);
        const float kink=smooth(.75f,.988f,std::abs(x));
        const float y=lerp(breadth(x)-.148f,breadth(x)+.008f,v);
        return V3{x,y,.14f+.062f*kink*v-.011f*std::sin(Pi*u)};
    };
    skin(g,carbon,22,4,rocker);
    skin(g,edge,22,1,[&](float u,float v){return rocker(u,1)-Up*(.033f*v);});
    skin(g,carbon,22,2,[&](float u,float v){
        const V3 p=rocker(u,1)-Up*.033f;
        return lerp(p,V3{p.x,0,.104f},v);
    });
    seam(g,copper,22,[&](float u){return rocker(u,1)-Up*.005f;},.0035f);
}

void flanks(Geo g,Mat paint) {
    wheelWell(g,paint,false);
    wheelWell(g,paint,true);
    doors(g,paint);
    for(bool front:{false,true}) {
        const float a=front?axle+cut:tail, b=front?nose:-axle-cut;
        skin(g,paint,18,8,[&](float u,float v){
            const float x=lerp(a,b,u);
            return flank(x,lerp(sill,shoulder(x),v));
        },true);
        skin(g,carbon,18,3,[&](float u,float v){
            const float x=lerp(a,b,u);
            const float inner=front?0.f:.79f*smooth(-1.752f,tail,x);
            return lerp(flank(x,sill),station(x,inner,sill),v);
        });
    }
    const auto wing=[&](float a,float b,int n,bool rear) {
        skin(g,paint,n,12,[&](float u,float v){return fender(lerp(a,b,u),v,rear);});
    };
    wing(tail,hoop,43,true);
    wing(hoop,post,19,false);
    wing(post,lerp(post,hinge,.94f),12,false);
    wing(lerp(post,hinge,.94f),hinge,3,false);
    wing(hinge,latch,28,false);
    wing(latch,nose,7,false);
    skin(g,paint,7,13,[](float u,float v){return bonnet(lerp(latch,nose,u),v);});
    skin(g,carbon,13,2,[](float u,float v){return lerp(windscreen(0,u*(.555f/.77f)),bonnet(hinge,u),v);},true);
    seam(g,copper,6,[](float u){return bonnet(lerp(latch,nose,u),0)+Up*.001f;},.004f);
    // Rising back of the window next to the thick, removable roof hoop.
    const auto join=[](float u,float v){
        const V3 a=fender(hoop,u), b=fender(hoop,u,true);
        return lerp(a,b,v)+(window(0,v)-lerp(window(0,0),window(0,1),v))*(1-u);
    };
    skin(g,paint,11,8,[&](float u,float v){return join(u*(11.f/12),v);});
    for(int i=0;i<8;++i)
        g.tri(join(11.f/12,i/8.f),join(1,0),join(11.f/12,(i+1)/8.f),paint);
}

void canopy(Geo g,Mat paint) {
    const auto pane=[&](auto point,float u0,float u1,float v0,float v1,Mat m,int n,int k,bool flip){
        skin(g,m,n,k,[&](float u,float v){return point(lerp(u0,u1,u),lerp(v0,v1,v));},flip);
    };
    pane(windscreen,0,.038f,0,1,joint,2,22,true);
    pane(windscreen,.038f,.956f,0,.974f,glass(0x203944,.4f),13,22,true);
    pane(windscreen,.038f,.956f,.974f,1,carbon,13,2,true);
    pane(windscreen,.956f,1,0,1,joint,2,22,true);
    pane(window,0,.10f,0,1,paint,4,10,true);
    pane(window,.10f,.137f,0,1,carbon,2,10,true);
    pane(window,.137f,.954f,0,.056f,joint,16,2,true);
    pane(window,.137f,.954f,.056f,.951f,glass(0x192c34,.44f),16,10,true);
    pane(window,.137f,.954f,.951f,1,carbon,16,2,true);
    pane(window,.954f,1,0,1,carbon,2,10,true);
    pane(roof,0,1,0,.891f,paint,15,13,false);
    pane(roof,0,1,.891f,.923f,copper,15,1,false);
    pane(roof,0,1,.923f,1,carbon,15,3,false);
    seam(g,joint,18,[](float u){return roof(0,u);},.004f);
    seam(g,joint,16,[](float u){return window(u,0);},.005f);
    seam(g,carbon,14,[](float u){return windscreen(u,1);},.008f);
    seam(g,copper,12,[](float u){return roof(u,0)+Up*.001f;},.004f);

    // Stand the mirror clear of the curved corner of the windscreen.
    const auto stalk=[](float u){
        return bezier({.431f,.798f,.719f},{.462f,.901f,.779f},{.366f,.926f,.868f},{.302f,1.046f,.874f},u);
    };
    for(int i=0;i<7;++i) g.cone(stalk(i/7.f),stalk((i+1)/7.f),.021f-i*.001f,.020f-i*.001f,carbon,7,false);
    g.ellipsoid(stalk(0),{.059f,.041f,.023f},carbon,10,5);
    const auto cap=[](float u,float v){
        const float t=Tau*u, radius=std::cos(v*1.542f);
        const float y=std::cos(t)*radius;
        return V3{.23f+.166f*std::sin(v*1.542f)-.028f*y,1.051f+.112f*y,
                  .91f+.014f*y+.061f*std::sin(t)*radius*(1-.113f*y)};
    };
    skin(g,carbon,20,2,[&](float u,float v){return cap(u,v*.16f);});
    skin(g,paint,20,6,[&](float u,float v){return cap(u,.16f+.84f*v);});
    const V3 hub{.225f,1.051f,.91f};
    for(int i=0;i<20;++i) {
        const float a=i/20.f,b=(i+1)/20.f;
        g.tri(hub,cap(b,0),cap(a,0),glass(0x9cbdcc,.76f));
        g.tri({.397f,1.051f,.91f},cap(a,1),cap(b,1),paint);
    }
}

void engineCover(Geo g,Mat paint) {
    // Black engine window tapers away to the tail, outside the passenger glazing.
    const auto cover=[](float u,float v){
        const float x=lerp(-2.105f,hoop,u);
        const float w=section(u,{{0,.463f},{.044f,.672f},{.32f,.752f},{.68f,.771f},{1,.593f}});
        return deck(x,v*w);
    };
    skin(g,smoked,30,9,cover);
    skin(g,carbon,30,2,[&](float u,float v){return cover(u,1+.054f*v);});
    skin(g,paint,30,6,[&](float u,float v){
        const V3 a=cover(u,1.054f);
        return deck(lerp(-2.105f,hoop,u),lerp(a.y/deck(lerp(-2.105f,hoop,u),1).y,1.f,v));
    });
    skin(g,paint,9,14,[](float u,float v){return deck(lerp(tail,-2.105f,u),v);});
    seam(g,copper,8,[](float u){return deck(lerp(tail,-2.105f,u),0)+Up*.001f;},.004f);
    seam(g,carbon,30,[&](float u){return cover(u,1);},.005f);
    seam(g,joint,32,[](float u){return fender(lerp(-2.214f,hoop,u),.355f,true);});
    // Shallow spine over the intake behind the removable roof.
    const auto intake=[](float u,float v) {
        const float x=lerp(-1.595f,-.234f,u);
        const float w=section(u,{{0,.038f},{.45f,.119f},{.92f,.166f},{1,.147f}});
        const float z=section(u,{{0,.878f},{.39f,1.06f},{.73f,1.198f},{.91f,1.21f},{1,1.199f}});
        return V3{x,w*v,z-.011f*v*v-.045f*v*v*v*v};
    };
    skin(g,carbon,23,7,intake);
    skin(g,edge,23,1,[&](float u,float v){
        return intake(u,1)-Up*(.053f*v);
    });
    skin(g,dark,7,1,[&](float u,float v){return lerp(intake(1,u),roof(.383f,.257f*u)-Up*.013f,v);},true);
    seam(g,edge,8,[&](float u){return intake(1,u);},.005f);
    seam(g,copper,10,[&](float u){return intake(.77f+.23f*u,.967f);},.004f);
}

// The fin has a broad bonded root, a swept leading edge and a clipped, undercut trailing tip.
void stabilizer(Geo g) {
    const auto fin=[](float u,float v,float face){
        const float front=section(v,{{0,-.794f},{.52f,-1.277f},{.935f,-1.761f},{1,-1.844f}});
        const float rear=section(v,{{0,-1.826f},{.24f,-1.738f},{.85f,-2.008f},{.946f,-1.988f},{1,-1.931f}});
        const float x=lerp(rear,front,u);
        const float y=.273f+.162f*v+.036f*u;
        const float foot=lerp(-1.826f,-.794f,u);
        const float base=deck(foot,(.273f+.036f*u)/deck(foot,1).y).z-.006f;
        const float z=lerp(base,1.115f+.015f*u,v);
        const float foil=.006f+(.012f+.013f*std::sin(Pi*u))*(1-v);
        return V3{x,y+face*foil,z};
    };
    for(float face:{-1.f,1.f}){
        skin(g,carbon,14,12,[&](float u,float v){return fin(u,v,face);},face>0);
        skin(g,copper,9,1,[&](float u,float v){return fin(u,.955f+.043f*v,face)+side*(face*.001f);},face>0);
    }
    for(float end:{0.f,1.f})
        skin(g,edge,12,2,[&](float u,float v){return fin(end,u,2*v-1);},end>0);
    skin(g,edge,9,2,[&](float u,float v){return fin(u,1,2*v-1);});
    g.beam({-1.772f,0,.916f},{-1.772f,.35f,.916f},.043f,.036f,carbon);
}

void headlights(Geo g) {
    // Long, hooked light pipes follow the wheel pods down to the leading edge.
    const auto lens=[](float u,float v,float lift){
        const float t=.5f-.5f*std::cos(Pi*u);
        const float x=lerp(1.78f,2.292f,t);
        const float center=lerp(.739f,.649f,t);
        const float width=(.098f+.086f*t)*(.045f+.955f*std::sin(Pi*u));
        return fender(x,center+width*v)+Up*lift;
    };
    skin(g,carbon,22,7,[&](float u,float v){return lens(u,2*v-1,.005f);});
    skin(g,smoked,22,7,[&](float u,float v){return lens(u,(2*v-1)*.876f,.01f);});
    for(float sign:{-1.f,1.f}) {
        skin(g,lit(0xe5f7ff,sign<0?5.f:3.f),18,2,[&](float u,float v){
            const float t=lerp(sign<0?.105f:.32f,.956f,u);
            const float width=sign<0?.222f:.123f;
            return lens(t,sign*(.79f-width*(1-v)),.015f);
        },sign<0);
        seam(g,nickel,16,[&](float u){return lens(u,sign,.006f);},.0022f);
    }
    // Follow the curvature of the pod through each scalloped reflector.
    for(float u:{.389f,.53f,.666f}){
        const auto cell=[&](float a,float r,float h){
            const V2 d=dir(Tau*a);
            return lens(u+.054f*r*d.x,.065f+.421f*r*d.y,h);
        };
        const auto ring=[&](Mat m,float a,float b,float h,float k){
            skin(g,m,12,1,[&](float t,float v){return cell(t,lerp(a,b,v),lerp(h,k,v));});
        };
        ring(edge,1,.86f,.009f,.018f);
        ring(nickel,.86f,.678f,.018f,.013f);
        ring(Mat{0x435e74,.14f,.48f},.678f,.482f,.013f,.019f);
        const Mat core=lit(0xd4f1ff,4);
        for(int i=0;i<12;++i)
            g.tri(cell(0,0,.022f),cell(i/12.f,.482f,.019f),cell((i+1)/12.f,.482f,.019f),core);
    }
}

void airDam(Geo g,Mat paint) {
    const auto top=[](float u){
        return u<.25f?bonnet(nose,4*u):fender(nose,(u-.25f)/.75f);
    };
    const auto chin=[&](float u){
        const float h=.274f+.078f*smooth(.34f,.8f,u)-.18f*smooth(.83f,1,u);
        const V3 p=station(nose,top(u).y,h);
        return lerp(p,flank(nose,h),smooth(.874f,1,u));
    };
    const auto lip=[&](float u) {
        const V3 p=station(nose,top(u).y,sill);
        return lerp(p,flank(nose,sill),smooth(.874f,1,u));
    };
    const auto returnWall=[&](float u,float v){
        return lerp(lip(u),chin(u),v)-ahead*((.126f+.045f*smooth(.32f,.64f,u))*smooth(.94f,.82f,u));
    };
    skin(g,paint,36,5,[&](float u,float v){
        return lerp(chin(u),top(u),v)+ahead*(.081f*v*(1-v));
    });
    skin(g,paint,6,4,[&](float u,float v){return lerp(lip(.86f+.14f*u),chin(.86f+.14f*u),v);});
    skin(g,dark,26,4,[&](float u,float v){return returnWall(.86f*u,v);});
    skin(g,carbon,26,3,[&](float u,float v){return lerp(chin(.86f*u),returnWall(.86f*u,1),v);},true);
    skin(g,carbon,6,2,[&](float u,float v){return lerp(lerp(lip(.86f),chin(.86f),u),returnWall(.86f,u),v);});
    skin(g,carbon,12,1,[&](float u,float v){
        return lerp(lip(.86f*u),returnWall(.86f*u,0),v);
    });
    // Radiator vanes in shadow, with a rounded bar between the two brake feeds.
    for(int i=1;i<=17;++i) {
        const float t=.027f*i;
        g.beam(returnWall(t,0),returnWall(t,1),.007f,.014f,carbon);
    }
    const auto blade=[&](float u,float v){
        const float t=lerp(.376f,.483f,u)+.094f*v;
        return lerp(lip(t),chin(t),v)-ahead*(.071f*u+.041f*std::sin(Pi*v));
    };
    skin(g,carbon,5,8,blade);
    seam(g,edge,8,[&](float u){return blade(0,u);},.009f);
    for(float h:{.24f,.57f}){
        skin(g,edge,10,2,[&](float u,float v){
            const float t=.57f+.286f*u;
            return returnWall(t,h)+ahead*((.047f+.083f*v)*std::sin(Pi*u))-Up*(.015f*v);
        },true);
    }
    const auto splitter=[](float u,float v) {
        const float y=u*(.985f-.024f*v);
        const float a=2.435f-.234f*y*y-.182f*smooth(.806f,.985f,y);
        return V3{lerp(1.764f,a,v),y,.118f+.021f*smooth(.78f,.985f,y)+.008f*v};
    };
    skin(g,carbon,24,6,splitter,true);
    skin(g,edge,24,2,[&](float u,float v){return splitter(u,1)-Up*(.034f*v);},true);
    skin(g,carbon,24,4,[&](float u,float v){return splitter(u,v)-Up*.034f;});
    skin(g,edge,6,2,[&](float u,float v){return splitter(1,u)-Up*(.034f*v);});
    seam(g,copper,22,[&](float u){return splitter(u,1)-Up*.009f;},.003f);
    seam(g,copper,5,[&](float u){return lerp(chin(0),top(0),u)+ahead*(.082f*u*(1-u));},.004f);
    seam(g,copper,4,[&](float u){return lerp(lip(0),chin(0),u);},.005f);
}

V3 tailEdge(float u) {
    return u<.36f?deck(tail,u/.36f):fender(tail,(u-.36f)/.64f,true);
}

V3 apron(float u,float v) {
    const float y=tailEdge(u).y;
    const float low=section(u,{{0,.252f},{.21f,.267f},{.306f,.325f},{.57f,.325f},
                               {.699f,.179f},{.80f,.166f},{.943f,.21f},{1,sill}});
    const float z=lerp(low,.606f-.087f*smooth(.62f,1,u),v);
    const float inset=.102f-.05f*v+.038f*smooth(.63f,.238f,v);
    V3 a=station(tail,y,z)+ahead*inset;
    return lerp(a,flank(tail,z),smooth(.79f,1,u));
}

V3 tailLamp(float u,float v,float depth) {
    const float t=.5f-.5f*std::cos(Pi*u);
    const float y=lerp(.394f,.872f,t);
    const float h=.652f+.035f*t+.026f*std::sin(Pi*t);
    const float w=(.005f+.061f*std::sin(Pi*u))*(.793f+.29f*t);
    return station(tail,y,h+w*v)+ahead*(depth-.025f*std::sin(Pi*u)+.012f*t);
}

void transom(Geo g,Mat paint) {
    skin(g,paint,36,5,[](float u,float v){
        return lerp(apron(u,1),tailEdge(u),v)-ahead*(.041f*v*(1-v));
    },true);
    skin(g,dark,26,6,[](float u,float v){return apron(.82f*u,v);},true);
    skin(g,paint,8,7,[](float u,float v){return apron(.82f+.18f*u,v);},true);
    // Long lower lip below the lamps and an open vertical outlet behind each rear tire.
    skin(g,carbon,30,3,[](float u,float v){
        return apron(.82f*u,1-v*.074f)-ahead*(.012f+.031f*v);
    });
    for(float h:{.48f,.76f}) {
        skin(g,edge,22,2,[&](float u,float v){
            return apron(.19f+.644f*u,h)+V3{-.007f-.048f*v,0,.014f*v};
        },true);
    }
    const auto wheelExit=[](float u,float v){
        const float x=lerp(-2.334f,-2.019f,u)+.103f*(1-v);
        const float z=lerp(.245f+.055f*u,.50f+.081f*u,v);
        return flank(x,z)+side*(.004f+.014f*v);
    };
    skin(g,dark,10,5,wheelExit,true);
    skin(g,carbon,10,3,[&](float u,float v){
        return wheelExit(u,0)+V3{.004f*v,.015f*v,-.036f*v};
    });
    skin(g,paint,8,3,[&](float u,float v){
        return wheelExit(1,u)+V3{.068f*v,.011f*std::sin(Pi*v),.008f*v};
    });
    // Recessed scarlet lenses. The illuminated perimeters are in jeskoLamps.
    skin(g,carbon,22,6,[](float u,float v){return tailLamp(u,2*v-1,-.01f);},true);
    skin(g,redLens,22,5,[](float u,float v){return tailLamp(u,(2*v-1)*.845f,-.016f);},true);
    for(float sign:{-1.f,1.f}) {
        skin(g,paint,22,4,[&](float u,float v){
            const V3 p=tailLamp(u,sign,-.01f);
            const float arc=std::sin(Pi*u);
            const float height=sign>0?.023f+.015f*arc:.103f;
            return p+V3{(.097f+.115f*u)*v,0,(height*sign-.052f*u*u)*v};
        },sign>0);
        seam(g,edge,20,[&](float u){return tailLamp(u,sign,-.013f);},.004f);
    }
    seam(g,redLens,13,[](float u){return tailLamp(.19f+.688f*u,.1f,-.02f);},.008f);
    const auto bar=[](float u,float v){
        return apron(.252f+.582f*u,.164f+.104f*v)-ahead*(.036f+.03f*std::sin(Pi*u));
    };
    skin(g,carbon,16,3,bar,true);
    skin(g,redLens,8,2,[&](float u,float v){return bar(.264f+.277f*u,.17f+.63f*v)-ahead*.004f;},true);
    seam(g,lit(0xf51b12,1.35f),6,[&](float u){return bar(.284f+.237f*u,.5f)-ahead*.006f;},.007f);
}

// Single flattened Inconel outlet with a rolled edge, a deep black bore and a thin center web.
void outlet(Geo g) {
    const auto rim=[](float u,float scale,float dx){
        const float a=Pi*u;
        const auto curve=[](float t){return std::copysign(std::pow(std::abs(t),.583f),t);};
        const float y=.161f*curve(std::max(0.f,std::sin(a)))*scale;
        const float z=.067f*curve(std::cos(a))*scale;
        return V3{-2.397f+dx+.29f*y*y,y,.521f+z};
    };
    const auto strip=[&](float r0,float x0,float r1,float x1,Mat mat){
        skin(g,mat,22,2,[&](float u,float v){return rim(u,lerp(r0,r1,v),lerp(x0,x1,v));});
    };
    strip(1.42f,.109f,1.24f,.027f,carbon);
    strip(1.24f,.027f,1.07f,.019f,edge);
    strip(1.07f,.019f,1.f,0,nickel);
    strip(1.f,0,.921f,.002f,steel(0x9b9084));
    strip(.921f,.002f,.834f,.077f,steel(0x322d2a,.53f));
    const V3 hub{-2.316f,0,.521f};
    for(int i=0;i<22;++i)g.tri(hub,rim(i/22.f,.834f,.077f),rim((i+1)/22.f,.834f,.077f),dark);
}

void diffuser(Geo g) {
    const auto tunnel=[](float u,float v){
        const float y=.845f*u;
        const float z=section(u,{{0,.243f},{.214f,.259f},{.32f,.313f},{.594f,.313f},
                                 {.72f,.167f},{.822f,.154f},{1,.199f}});
        return V3{lerp(-1.781f,-2.329f+.162f*u*u,v),y,lerp(.104f,z,v*v)};
    };
    skin(g,carbon,24,8,tunnel,true);
    skin(g,edge,24,2,[&](float u,float v){return tunnel(u,1)+V3{-.015f*v,0,.021f*v};},true);
    skin(g,carbon,24,2,[&](float u,float v){
        return lerp(tunnel(u,1)+V3{-.015f,0,.021f},apron(.953f*u,0),v);
    },true);
    for(float t:{.263f,.58f,.815f}) {
        const auto strake=[&](float u,float v) {
            V3 p=tunnel(t,u);
            p.z=lerp(.098f+.015f*u,p.z+.021f,v);
            p.x+=.058f*u*(1-v);
            return p;
        };
        for(float sign:{-1.f,1.f})
            skin(g,carbon,9,2,[&](float u,float v){return strake(u,v)+side*(.008f*sign);},sign<0);
        skin(g,edge,4,1,[&](float u,float v){return strake(1,u)+side*(.016f*v-.008f);});
    }
}

} // namespace

void jesko(Geo g,const Spec& s,Mesh* hood) {
    Mesh body,panel;
    Geo half{body};
    const Mat paint=lacquer(s.color);
    flanks(half,paint);
    frontLid({panel},half,paint,hood!=nullptr);
    canopy(half,paint);
    engineCover(half,paint);
    stabilizer(half);
    headlights(half);
    airDam(half,paint);
    transom(half,paint);
    diffuser(half);
    outlet(half);
    mirrorBody(g,body);
    mirrorBody(hood?Geo{*hood}:g,panel);
    g.beam({-2.39f,0,.462f},{-2.39f,0,.58f},.005f,.005f,steel(0x837870));
    g.box(s.plate+ahead*.044f,{.053f,.397f,.164f},carbon);
    g.tube(s.plate+V3{.025f,0,.09f},s.plate+V3{.003f,0,.09f},.011f,smoked,9);
}

void jeskoLamps(Geo g,Mat brake,bool reversing) {
    const Mat reverse=reversing?lit(0xfff6ed,6):smoked;
    for(float sign:{-1.f,1.f}){
        const auto lens=[&](float u,float v){
            V3 p=tailLamp(u,v,-.024f);
            p.y*=sign;
            return p;
        };
        // Curl back above the outer corner, leaving the inboard end open.
        for(float arc:{-1.f,1.f}) {
            skin(g,brake,18,2,[&](float u,float v){
                return lens(lerp(arc>0?.45f:.113f,1.f,u),arc*(.475f+.288f*v));
            },arc*sign>0);
        }
        skin(g,reverse,9,1,[&](float u,float v){return lens(.218f+.338f*u,-.21f+.175f*v);},sign>0);
    }
    g.quad({-1.796f,-.257f,.906f},{-1.796f,-.257f,.926f},
           {-1.796f,.257f,.926f},{-1.796f,.257f,.906f},brake);
}

} // namespace night

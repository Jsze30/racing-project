#include "NSBoatyard.h"

namespace night {
namespace {
using namespace yard;

constexpr Mat Lacquer{0x0c0e11,.10f,.05f,0,Surface::Paint}, Brass=steel(0xd8a94a,.20f), LitBrass{0xf0bf62,.24f,.55f,.55f}, Velvet{0x7d1420,.86f}, Gold{0xe0b355,.32f,.6f,.25f},
              Paper=lit(0xff3b22,2.6f), Flame=lit(0xffb35a,3.2f), Thread=lit(0xff5a30,1.8f), Board{0x23262b,.42f};
constexpr float Stern=-5.05f, Bow=5.35f, Poop=-3.05f, Prow=2.35f, Floor=.10f, Stand=.64f;

// Long and thin as a leaf, and bent like one: both ends stand high over the water.
float rail(float x) {return section(x,{{Stern,1.52f},{-4.5f,1.13f},{-3.6f,.80f},{-2,.58f},{0,.50f},{2,.58f},{3.6f,.80f},{4.6f,1.10f},{Bow,1.50f}});}
float beam(float x) {return section(x,{{Stern,.02f},{-4.6f,.22f},{-3.6f,.50f},{-2,.72f},{0,.80f},{1.6f,.73f},{3.2f,.49f},{4.5f,.18f},{Bow,.02f}});}
float foot(float x) {return section(x,{{Stern,1.02f},{-4.5f,.44f},{-3.6f,.04f},{-2.4f,-.15f},{0,-.21f},{2.2f,-.15f},{3.5f,.05f},{4.5f,.46f},{Bow,1.02f}});}
float flat(float x) {return section(x,{{Stern,0},{-4.2f,.07f},{-3,.32f},{0,.50f},{2.2f,.38f},{3.8f,.12f},{Bow,0}});}
V3 flank(float x,float v) {return {x,lerp(flat(x),beam(x),v)+.06f*std::sin(Pi*v)*smooth(Bow,3.5f,std::abs(x)),lerp(foot(x),rail(x),v)};}
float deck(float x,float y) {
    const float w=sat(std::abs(y)/std::max(.01f,beam(x)));
    return rail(x)+(1-w*w)*.09f*smooth(Bow,3.8f,std::abs(x));
}
float opening(float x) {return beam(x)-.10f;}
float lining(float x,float z) { // Of the well, which follows the side inward as it goes down.
    return std::max(.02f,std::min(opening(x),flank(x,sat((z-foot(x))/(rail(x)-foot(x)))).y-.08f));
}

void hull(Geo g,Mat paint,int detail) {
    const int n=steps(detail,46,6);
    const auto at=[](float u) {const float s=2*u-1; return lerp(Stern,Bow,.5f+.5f*(s*(1.35f-.35f*s*s)));};
    plate(g,Lacquer,n,steps(detail,3),[&](float u,float v) {const float x=at(u); return V3{x,flat(x)*v,foot(x)-.04f*(1-v*v)};},{0,0,-1});
    // Black sides, a band of the livery under the rail between two threads of light.
    const auto side=[&](Mat m,float a,float b,int k) {plate(g,m,n,k,[&](float u,float v) {return flank(at(u),lerp(a,b,v));},{0,1,0});};
    side(Lacquer,0,.72f,steps(detail,6));
    side(paint,.72f,.90f,steps(detail,2));
    side(Lacquer,.90f,1,1);
    if (detail<2) bar(g,[&](float t) {const float x=at(lerp(.004f,.996f,t)); return V3{x,beam(x)+.004f,rail(x)};},n,.026f,.026f,Lacquer,detail ? 4 : 7);
    if (detail<2) for (float v:{.70f,.92f}) bar(g,[&](float t) {return flank(at(lerp(.03f,.97f,t)),v)+V3{0,.007f,0};},n,.007f,.007f,v<.8f ? Thread : Brass,detail ? 3 : 5);
    // Decks in front and behind, and the narrow rail beside the passengers.
    const auto lay=[&](float a,float b,bool open,int k,Mat m) {
        plate(g,m,k,steps(detail,open ? 1 : 5,1),[&](float u,float v) {
            const float x=lerp(a,b,u),y=lerp(open ? opening(x) : 0.f,beam(x),v);
            return V3{x,y,deck(x,y)};
        },Up);
    };
    lay(Prow,Bow,false,steps(detail,18,3),Lacquer);
    lay(Poop,Prow,true,steps(detail,20,3),Lacquer);
    lay(Stern,-4.42f,false,steps(detail,6,2),Lacquer);
    // The gondolier's platform stands level inside the rails.
    const float step=-4.42f;
    plate(g,Lacquer,steps(detail,8,2),1,[&](float u,float v) {const float x=lerp(step,Poop,u); return V3{x,lerp(opening(x),beam(x),v),deck(x,beam(x))};},Up);
    plate(g,Lacquer,steps(detail,8,2),1,[&](float u,float v) {const float x=lerp(step,Poop,u); const float z=lerp(rail(x),std::min(Stand,rail(x))-.02f,v); return V3{x,lining(x,z),z};},{0,-1,0});
    const int planks=detail ? 1 : 5;
    for (int i=0;i<planks;++i) plate(g,Board,steps(detail,6,2),1,[&](float u,float v) {
        const float x=lerp(step,Poop,u),w=(float(i)+lerp(.03f,.97f,v))/float(planks);
        return V3{x,lining(x,Stand)*w,std::min(Stand,rail(x))};
    },Up);
    plate(g,Dark,steps(detail,6,2),1,[&](float u,float v) {const float x=lerp(step,Poop,u); return V3{x,lining(x,Stand)*v,std::min(Stand,rail(x))-.012f};},Up);
    const auto wall=[&](float x,float z0,float z1,float out) {
        plate(g,Lacquer,1,steps(detail,5),[&](float u,float v) {const float z=lerp(z0,z1,v); return V3{x,lining(x,z)*u,z};},{out,0,0});
    };
    wall(step,Stand-.02f,deck(step,0),1);
    wall(Poop,Floor,std::min(Stand,rail(Poop)),1);
    wall(Prow,Floor,deck(Prow,0),-1);
    // The stem and the stern post, two fingers wide.
    for (float x:{Stern,Bow}) plate(g,Lacquer,1,steps(detail,6),[&](float u,float v) {const V3 p=flank(x,v); return V3{x,p.y*u,p.z};},{x,0,0});
    // The well.
    plate(g,Velvet,steps(detail,20,3),steps(detail,5),[&](float u,float v) {const float x=lerp(Poop,Prow,u),z=lerp(deck(x,opening(x)),Floor-.01f,v); return V3{x,lining(x,z),z};},{0,-1,0});
    plate(g,Board,steps(detail,20,4),1,[&](float u,float v) {const float x=lerp(Poop,Prow,u); return V3{x,lining(x,Floor)*v,Floor};},Up);
    if (detail) return;
    // Carved panel with a gold border on the long foredeck.
    const auto line=[&](float inset,float r,Mat m) {
        bar(g,[&](float t) {
            const float x=lerp(2.62f+inset,4.45f-inset,t),y=(beam(x)-.09f-inset)*std::pow(std::sin(Pi*lerp(.10f,.93f,t)),.28f);
            return V3{x,y,deck(x,y)+.006f};
        },22,r,r,m,5);
    };
    line(0,.009f,Gold);
    line(.045f,.005f,Thread);
    // Leaves that roll up between the borders, each a smaller copy of the last.
    for (int i=0;i<4;++i) {
        const float x0=2.90f+.36f*float(i),size=.150f-.026f*float(i),turn=i%2 ? -1.f : 1.f;
        bar(g,[&](float t) {
            const float a=turn*(.6f+2.9f*Pi*t),r=size*(1-.82f*t);
            const float x=x0+r*std::cos(a),y=std::max(.012f,(beam(x0)-.10f)*.50f+r*std::sin(a));
            return V3{x,y,deck(x,y)+.004f};
        },18,.0065f,.0065f,Gold,4);
    }
    // The planks of her sides, and a keel band of brass that takes the ground.
    for (float v:{.22f,.46f}) bar(g,[&](float t) {return flank(at(lerp(.05f,.95f,t)),v)+V3{0,.001f,0};},24,.006f,.004f,Mat{0x2a2e35,.3f},3);
    plate(g,Brass,20,1,[&](float u,float v) {const float x=lerp(-4.2f,4.2f,u); return V3{x,lerp(0.f,.035f,v),foot(x)-.056f};},-Up);
    plate(g,Brass,20,1,[&](float u,float v) {const float x=lerp(-4.2f,4.2f,u); return V3{x,.035f,foot(x)-lerp(.056f,.030f,v)};},{0,1,0});
}

// The iron at the bow: six teeth for six quarters, one that looks back, and a doge's cap on top. Here it is brass and glows.
void ferro(Geo g,int detail) {
    const auto spine=[](float t) { // From under the bow up into the cap.
        return V3{section(t,{{0,4.35f},{.25f,5.05f},{.45f,5.40f},{.62f,5.50f},{.80f,5.50f},{1,5.44f}}),0,section(t,{{0,.30f},{.25f,.78f},{.45f,1.18f},{.62f,1.58f},{.80f,1.92f},{1,2.30f}})};
    };
    const auto wide=[](float t) {return section(t,{{0,.03f},{.3f,.07f},{.6f,.085f},{.70f,.13f},{.84f,.22f},{.95f,.17f},{1,.03f}});};
    const int n=steps(detail,26,5);
    const auto blade=[&](float t,float v) {return spine(t)+V3{lerp(-.62f,.62f,v)*wide(t)+(t>.66f ? .10f*smooth(.66f,.80f,t)*smooth(1.02f,.85f,t) : 0.f),0,0};};
    for (float s:{-1.f,1.f}) plate(g,LitBrass,n,2,[&](float u,float v) {return blade(u,v)+V3{0,s*.016f,0};},{0,s,0});
    for (float e:{0.f,1.f}) plate(g,Brass,n,1,[&](float u,float v) {return blade(u,e)+V3{0,lerp(-.016f,.016f,v),0};},{2*e-1,0,0});
    if (detail<2) for (int i=0;i<6;++i) {
        const V3 p=spine(lerp(.40f,.655f,float(i)/5));
        g.box(p+V3{.165f,0,0},{.25f,.028f,.034f},LitBrass);
    }
    if (detail<2) g.box(spine(.655f)+V3{-.16f,0,.02f},{.24f,.028f,.034f},LitBrass);
    if (detail<2) bar(g,[&](float t) {return blade(lerp(.05f,.97f,t),1)+V3{.010f,0,0};},n,.006f,.006f,Flame,3);
}

// Paper over hoops, gold at both ends and a tassel below.
void lantern(Geo g,V3 top,float r,int detail) {
    const int sides=detail==0 ? 14 : detail==1 ? 7 : 5;
    const V3 c=top-Up*(.10f+1.1f*r);
    if (detail<2) g.tube(top,c+Up*(1.0f*r),.005f,Brass,4,false);
    if (detail==0) {
        const int rings=12;
        std::vector<Sweep> path;
        for (int i=0;i<=rings;++i) {
            const float t=float(i)/rings,z=lerp(-1.02f,1.02f,t)*r,w=r*(std::sqrt(std::max(.10f,1-.80f*(2*t-1)*(2*t-1)))*(i%2 ? 1.f : .945f));
            path.push_back({c+Up*z,w,w});
        }
        sweep(g,path,Paper,sides,1,0,{1,0,0});
    } else g.ellipsoid(c,{r,r,1.05f*r},Paper,sides,detail==1 ? 6 : 3);
    for (float s:{-1.f,1.f}) g.tube(c+Up*(s*.98f*r),c+Up*(s*1.12f*r),.50f*r,Gold,detail ? 5 : 12);
    if (detail) return;
    g.cone(c-Up*(1.12f*r),c-Up*(1.85f*r),.05f*r,.13f*r,Gold,6);
}

// Stands as a skipper does, in white with a red sash and a straw hat.
void gondolier(Geo g,int detail) {
    const Mat red{0xa8161f,.7f},straw{0xe2c98f,.8f};
    Crew c;
    c.hip={-.06f,0,.955f};
    c.chest={0,0,1.445f};
    c.hand={V3{.52f,-.19f,1.10f},V3{.52f,.19f,1.10f}};
    c.foot={V3{-.16f,-.17f,0},V3{.05f,.16f,0}};
    c.suit=0x15181f;
    c.vest=0xece6d8;
    crew(g,c,detail);
    const int sides=detail==0 ? 20 : detail==1 ? 10 : 6;
    const V3 crown{.018f,0,1.672f};
    g.tube(crown,crown+Up*.012f,.185f,straw,sides);
    g.cone(crown+Up*.012f,crown+Up*.092f,.112f,.104f,straw,sides);
    if (detail>1) return;
    g.tube(crown+Up*.012f,crown+Up*.040f,.115f,red,sides);
    sweep(g,{{{-.054f,0,1.03f},.190f,.142f},{{-.048f,0,1.09f},.192f,.144f}},red,sides,1,.1f,{1,0,0});
    g.torus({.004f,0,1.485f},Up,.078f,.020f,red,sides,detail ? 3 : 6);
}

void aboard(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    const Mat silk{paint.color,.62f};
    const int soft=2-detail;
    // The seat of honour, wide enough for two, under the canopy.
    cushion(g,{-1.32f,0,.36f},{.62f,1.02f,.16f},.06f,Velvet,soft);
    g.box({-1.34f,0,.19f},{.52f,.98f,.18f},Lacquer);
    const auto back=[](float t,float z) {const float a=lerp(-1.f,1.f,t); return V3{-1.72f+.16f*a*a-.10f*(z-.4f),.60f*a,z+(z>.7f ? .12f*(1-a*a) : 0.f)};};
    const int m=detail==0 ? 24 : detail==1 ? 8 : 4;
    plate(g,Velvet,m,steps(detail,5),[&](float u,float v) {return back(u,lerp(.40f,.98f,v))+V3{detail ? 0.f : .014f*std::sin(8*Pi*u)*std::sin(5*Pi*v),0,0};},{1,0,0});
    plate(g,Lacquer,m,steps(detail,3),[&](float u,float v) {return back(u,lerp(.20f,.98f,v))-V3{.06f,0,0};},{-1,0,0});
    if (detail<2) bar(g,[&](float t) {return back(t,.98f)-V3{.03f,0,0};},m,.036f,.036f,Gold,detail ? 4 : 8);
    if (detail<2) for (float e:{0.f,1.f}) bar(g,[&](float t) {return back(e,lerp(.20f,.98f,t))-V3{.03f,0,0};},steps(detail,4),.036f,.036f,Gold,detail ? 4 : 8);
    if (detail<2) for (float s:{-1.f,1.f}) {
        cushion(g.local({-1.46f,s*.27f,.60f},0,.35f),{},{.12f,.36f,.34f},.055f,silk,soft);
        cushion(g,{.42f,s*.40f,.31f},{.42f,.34f,.12f},.045f,Velvet,1); // Stools along the sides.
        g.box({.42f,s*.40f,.18f},{.34f,.26f,.16f},Lacquer);
    }
    if (!detail) {
        g.quad({-1.0f,-.34f,Floor+.010f},{1.7f,-.34f,Floor+.010f},{1.7f,.34f,Floor+.010f},{-1.0f,.34f,Floor+.010f},Velvet);
        for (float s:{-1.f,1.f}) g.box({.35f,s*.31f,Floor+.016f},{2.6f,.024f,.012f},Gold);
        // Low table with a bottle and two glasses.
        g.tube({-.52f,0,Floor},{-.52f,0,.40f},.03f,Brass,8);
        g.tube({-.52f,0,.40f},{-.52f,0,.425f},.20f,Lacquer,18);
        g.torus({-.52f,0,.42f},Up,.20f,.008f,Brass,20,5);
        g.cone({-.55f,.05f,.425f},{-.55f,.05f,.60f},.035f,.030f,Mat{0x123a22,.12f,.2f},10);
        g.cone({-.55f,.05f,.60f},{-.55f,.05f,.70f},.030f,.011f,Mat{0x123a22,.12f,.2f},10);
        for (float s:{-1.f,1.f}) g.cone({-.45f,s*.08f,.427f},{-.45f,s*.08f,.52f},.012f,.030f,glass(0xc8dfe6,.2f),8);
    }
    // Canopy: four slender posts, a swept roof in lacquer lined with silk, lanterns at its corners.
    const float a=-1.98f,b=-.42f;
    const auto roof=[&](float u,float v,float drop) {
        const float x=lerp(a-.16f,b+.16f,u),s=2*u-1,y=v*.74f;
        return V3{x,y,2.08f-.24f*std::pow(v,1.7f)+.10f*s*s*s*s+.07f*v*v*v*v*s*s-drop};
    };
    const int k=steps(detail,12,2);
    plate(half,Lacquer,k,steps(detail,8,2),[&](float u,float v) {return roof(u,v,0);},Up);
    plate(half,silk,k,steps(detail,8,2),[&](float u,float v) {return roof(u,v,.035f);},-Up);
    band(half,Gold,k,[&](float t) {return roof(t,1,-.004f)+V3{0,.004f,0};},[&](float t) {return roof(t,1,.037f)+V3{0,.004f,0};},{0,1,0});
    for (float e:{0.f,1.f}) band(half,Gold,steps(detail,8,2),[&](float t) {return roof(e,t,-.004f)+V3{(2*e-1)*.004f,0,0};},[&](float t) {return roof(e,t,.037f)+V3{(2*e-1)*.004f,0,0};},{2*e-1,0,0});
    for (float x:{a,b}) {
        const float y=opening(x)+.035f;
        half.tube({x,y,rail(x)},{x,y*.95f,1.90f},.017f,Brass,detail ? 4 : 8,false);
        if (!detail) for (float z:{.8f,1.25f,1.7f}) half.torus({x,lerp(y,y*.95f,(z-rail(x))/(1.9f-rail(x))),z},Up,.021f,.008f,Gold,10,5);
    }
    if (detail<2) for (float e:{0.f,1.f}) for (float s:{-1.f,1.f}) {V3 p=roof(e,.96f,.04f); lantern(g,{p.x,s*p.y,p.z},.095f,detail);}
    else for (float e:{0.f,1.f}) for (float s:{-1.f,1.f}) g.ellipsoid({lerp(a-.1f,b+.1f,e),s*.70f,1.70f},{.10f,.10f,.11f},Paper,4,3);
    if (!detail) { // A fringe all round, and silk gathered at the rear posts.
        for (int i=0;i<30;++i) {const V3 p=roof((float(i)+.5f)/30,1,.036f); half.cone(p,p-Up*.055f,.004f,.013f,Gold,4,false);}
        for (float e:{0.f,1.f}) for (int i=0;i<14;++i) {const V3 p=roof(e,(float(i)+.5f)/14,.036f); half.cone(p,p-Up*.055f,.004f,.013f,Gold,4,false);}
        for (int row=0;row<3;++row) for (int i=0;i<7;++i) { // Buttons in the velvet.
            const V3 p=back(.5f+.125f*(float(i)-3)+(row%2 ? .0625f : 0.f)*(i<6 ? 1.f : 0.f),.56f+.14f*float(row));
            g.cone(p+V3{.004f,0,0},p+V3{.020f,0,0},.014f,.006f,Gold,6);
        }
        for (float s:{-1.f,1.f}) cloth(g,silk,8,6,[&](float u,float v) {
            const float z=lerp(1.86f,.72f,u),w=.30f*(1-.75f*std::sin(Pi*std::min(1.f,u*1.25f)));
            return V3{a+.02f+w*v,s*(.66f+.018f*std::sin(5*Pi*v)),z};
        },{0,1,0},.004f);
    }
    // The gondolier has a slim column with a lit bar where others have a wheel, and still carries the oar.
    const V3 hub{-3.38f,.18f,Stand+1.10f};
    g.cone({-3.24f,.18f,Stand},{-3.32f,.18f,Stand+1.05f},.055f,.030f,Lacquer,detail ? 5 : 10);
    if (detail<2) {
        for (float z:{.3f,.6f,.9f}) g.torus({lerp(-3.24f,-3.32f,z),.18f,Stand+z},Up,.050f-.018f*z,.006f,Flame,detail ? 6 : 14,4);
        cushion(g,{-3.31f,.18f,Stand+1.10f},{.09f,.16f,.09f},.025f,Lacquer,detail ? 0 : 1);
        plotter(g.local({-3.33f,.18f,Stand+1.215f},Pi,.5f),{.20f,.11f},0,detail);
    }
    Mesh grip;
    Geo w{grip};
    if (detail>1) w.beam({0,-.22f,0},{0,.22f,0},.028f,.028f,Brass);
    else for (float s:{-1.f,1.f}) pipe(w,{{.02f,0,0},{.01f,s*.08f,.015f},{0,s*.19f,0},{-.015f,s*.25f,-.015f}},.014f,Brass,detail ? 4 : 8,detail ? 1 : 3);
    out.parts.push_back({Watercraft::Moves::Wheel,hub,std::move(grip)});
    Mesh man;
    gondolier(Geo{man},detail);
    out.parts.push_back({Watercraft::Moves::Crew,{-3.90f,.18f,Stand},std::move(man)});
}

void fittings(Watercraft& out,Geo half,Geo g,int detail) {
    using enum Watercraft::Moves;
    // Rowlock and the oar laid along the rail.
    const float fx=-3.15f,fy=beam(fx)+.01f;
    if (detail<2) {
        pipe(g,{{fx,fy-.06f,.55f},{fx+.02f,fy-.03f,.95f},{fx-.05f,fy+.01f,1.12f},{fx+.05f,fy+.03f,1.24f},{fx+.12f,fy+.02f,1.20f}},.030f,Mat{0x5a3420,.35f},detail ? 4 : 8,detail ? 1 : 3);
        pipe(g,{{-3.05f,fy+.05f,1.21f},{-1.0f,.80f,.80f},{1.55f,.82f,.68f}},.019f,Mat{0xb07a45,.35f},detail ? 4 : 8,2);
        blade(g,{{{1.45f,.82f,.68f},.05f,.03f,{0,1,0}},{{1.9f,.80f,.68f},.05f,.03f,{0,1,0}}},Mat{0xb07a45,.35f},2);
        cushion(g,{2.05f,.815f,.685f},{1.05f,.020f,.15f},.009f,Lacquer,detail ? 0 : 1);
        cushion(g,{2.52f,.815f,.685f},{.10f,.026f,.156f},.009f,Gold,detail ? 0 : 1);
    }
    ferro(g,detail);
    // A comb of brass at the stern with the last lantern on it.
    const auto hook=[&](std::initializer_list<V3> path,float r) {
        std::vector<Sweep> line;
        for (const V3& p:path) line.push_back({p,r,r});
        sweep(g,line,Brass,detail==0 ? 8 : 4,detail ? 1 : 4,0,{0,1,0});
    };
    hook({{-4.95f,0,1.36f},{-5.10f,0,1.62f},{-5.06f,0,1.95f},{-4.86f,0,2.08f},{-4.72f,0,1.98f}},.020f);
    lantern(g,{-4.72f,0,1.99f},.13f,detail);
    // Two lanterns ride on the foredeck, and sea horses hold the cords.
    const V3 post{3.15f,0,deck(3.15f,0)};
    if (detail<2) {
        hook({post,post+V3{.02f,0,.45f},post+V3{.14f,0,.72f},post+V3{.32f,0,.72f}},.014f);
        lantern(g,post+V3{.32f,0,.73f},.115f,detail);
        for (float s:{-1.f,1.f}) {
            pipe(g,{{1.9f,s*.72f,.60f},{1.94f,s*.73f,.72f},{1.88f,s*.73f,.80f},{1.95f,s*.73f,.86f},{2.0f,s*.73f,.82f}},.017f,Gold,detail ? 4 : 7,detail ? 1 : 3);
            bar(g,[&](float t) {const float x=lerp(1.92f,-.42f,t); return V3{x,s*lerp(.73f,.98f*(opening(-.42f)+.035f),t),lerp(.80f,1.05f,t)-.20f*std::sin(Pi*t)};},steps(detail,14),.012f,.012f,Velvet,detail ? 3 : 6);
            V3 p=flank(4.55f,.80f);
            p.y=s*(p.y+.012f);
            sideLight(g,p,.10f*s,s<0 ? 0xff3424 : 0x3cf08c,detail);
        }
    }
    if (!detail) { // Her mooring line lies ready on the foredeck.
        const V3 p{4.02f,0,deck(4.02f,0)};
        for (int i=0;i<3;++i) g.torus(p+Up*(.012f+.020f*float(i)),Up,.105f-.012f*float(i),.013f,Mat{0xb9a77c,.9f},16,5);
        pipe(g,{p+V3{.10f,0,.02f},p+V3{.28f,.03f,.012f},{4.55f,0,deck(4.55f,0)+.02f}},.011f,Mat{0xb9a77c,.9f},5,3);
        g.tube({4.55f,0,deck(4.55f,0)-.01f},{4.55f,0,deck(4.55f,0)+.07f},.022f,Brass,10);
        g.ellipsoid({4.55f,0,deck(4.55f,0)+.075f},{.032f,.032f,.022f},Brass,10,5);
    }
    if (!detail) for (float s:{-1.f,1.f}) lettering(g,"LANTERNA",-3.35f,.105f,Gold,s,[](float x,float up) {return flank(x,.55f+up/.80f);},.008f);
    if (detail<2) half.box({.3f,.55f,.46f},{4.2f,.010f,.010f},Flame);
    // Quiet electric pod below the stern.
    Mesh pod;
    Geo r{pod};
    blade(r,{{{.08f,0,.12f},.22f,.05f,{0,1,0}},{{.06f,0,-.22f},.18f,.04f,{0,1,0}}},Brass,detail);
    sweep(r,{{{.13f,0,-.23f},.012f,.012f},{{.04f,0,-.23f},.045f,.045f},{{-.13f,0,-.23f},.040f,.040f}},Brass,detail ? 5 : 10,detail ? 1 : 3);
    const V3 stock{-4.42f,0,-.02f};
    out.parts.push_back({Outboard,stock,std::move(pod)});
    Mesh prop;
    screw(Geo{prop},.15f,3,Brass,detail);
    out.parts.push_back({Screw,{-4.60f,0,-.25f},std::move(prop),0,stock,true});
    g.tube({-4.42f,0,.60f},{-4.42f,0,.08f},.030f,Brass,detail ? 4 : 8);
}

} // namespace

void gondola(Watercraft& out,Mat paint,int detail) {
    // Black lacquer stays black. In her own colours the band and the silk are red.
    const Mat trim=paint.color==boatColor(Vessel::Gondola,0) ? lacquer(0x9c1b1f) : paint;
    Geo g{out.body};
    Mesh mesh;
    Geo half{mesh};
    hull(half,trim,detail);
    aboard(out,half,g,trim,detail);
    fittings(out,half,g,detail);
    mirrorBody(g,mesh);
}

} // namespace night

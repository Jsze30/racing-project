#include "NSBoatyard.h"

namespace night {
namespace {
using namespace yard;

// Eighteen metres of white hull under a laid teak deck, a low coachroof with the lamps on below, two wheels right aft and a
// gennaker rolled up on its sprit until somebody feels like going faster.
constexpr Mat Gel{0xeeece4,.26f}, Teak{0xa9794c,.66f}, Rim{0x7d4d2a,.34f}, Caulk{0x2a211a,.85f}, Antifoul{0x232a33,.72f}, Sail{0xf1ecdf,.74f}, Seam{0xd6cfbd,.78f},
              Spar=steel(0xd3d8db,.30f), Wire=steel(0xb9c0c5,.25f), Canvas{0xe6dfd0,.88f}, Lamp=lit(0xffc987,1.5f), Below{0xffbf78,.30f,.05f,1.15f};
constexpr float Stern=-8.65f, Tip=9.15f, Sole=.80f, Hatch=-1.90f, After=-7.60f, Coach=4.30f, MastX=1.40f, Out=1.44f, In=1.22f;
constexpr float Boom=3.25f, Peak=24.9f;

float along(float u) {return 1-std::pow(1-u,1.45f);}
float beam(float x) {return section(x,{{Stern,2.02f},{-6,2.32f},{-2.5f,2.45f},{1.5f,2.32f},{4.5f,1.72f},{7.2f,.84f},{8.6f,.27f},{Tip,.05f}});}
float sheer(float x) {return section(x,{{Stern,1.30f},{-3,1.30f},{3,1.42f},{Tip,1.72f}});}
float belly(float x) {return section(x,{{Stern,.30f},{-6.5f,-.10f},{-3,-.52f},{.5f,-.70f},{4,-.52f},{7,-.12f},{8.4f,.30f},{Tip,.95f}});}
// T is the share of the height from the canoe body to the rail.
V3 shell(float u,float t) {
    const float x=lerp(Stern,lerp(8.35f,Tip,t),along(u)),low=belly(x);
    return {x,beam(lerp(Stern,Tip,along(u)))*std::pow(std::max(0.f,1-(1-t)*(1-t)),.46f),lerp(low,sheer(x),t)};
}
float level(float u,float z) {
    float t=.4f;
    for (int i=0;i<5;++i) {const float x=lerp(Stern,lerp(8.35f,Tip,t),along(u)),low=belly(x); t=sat((z-low)/(sheer(x)-low));}
    return t;
}
V3 side(float x,float z) { // To starboard, at a length and a height.
    float a=0,b=1;
    for (int i=0;i<20;++i) {const float m=.5f*(a+b); (shell(m,level(m,z)).x<x ? a : b)=m;}
    return shell(a,level(a,z));
}
float deck(float x,float y) {const float w=y/beam(x); return sheer(x)+.06f*(1-w*w);}
V3 on(float x,float y,float up=.012f) {return {x,y,deck(x,y)+up};}
float inner(float x) {return section(x,{{Hatch,Out},{1,1.32f},{2.8f,.98f},{3.8f,.55f},{Coach,.06f}});}
float roof(float x) {return section(x,{{Hatch,.50f},{.8f,.46f},{3,.27f},{Coach,.03f}});}

void hullShell(Geo g,Mat paint,Mat accent,int detail) {
    const int n=steps(detail,42,8);
    const auto part=[&](Mat m,int across,const auto& a,const auto& b,V3 out,bool round=false) {
        plate(g,m,n,across,[&](float u,float v) {return shell(u,lerp(a(u),b(u),round ? v*v : v));},out);
        plate(g,m,steps(detail,6,1),across,[&](float s,float v) {const V3 p=shell(0,lerp(a(0),b(0),round ? v*v : v)); return V3{p.x,p.y*s,p.z};},{-1,0,0});
    };
    const auto at=[](float z) {return [z](float u) {return level(u,z);};};
    const auto low=[](float) {return 0.f;};
    const auto top=[](float) {return 1.f;};
    const auto cove=[](float d) {return [d](float) {return 1-d;};};
    part(Antifoul,steps(detail,9,3),low,at(.08f),{0,.4f,-1},true);
    part(accent,1,at(.08f),at(.20f),{0,1,0});
    if (detail<2) {
        part(paint,steps(detail,6),at(.20f),cove(.135f),{0,1,0});
        part(accent,1,cove(.135f),cove(.105f),{0,1,0});
        part(paint,1,cove(.105f),top,{0,1,0});
    } else part(paint,2,at(.20f),top,{0,1,0});
    plate(g,paint,1,steps(detail,6,3),[](float s,float v) {const V3 p=shell(1,v); return V3{p.x,p.y*(1-s),p.z};},{1,0,0});
    // Lit ports in the topsides.
    if (detail<2) for (float x:{4.7f,3.3f,-.2f,-1.5f,-2.8f}) {
        const float half=x<3 ? .40f : .26f,lift=detail ? .03f : .010f;
        plate(g,Mat{0x10151a,.2f,.3f},detail ? 1 : 4,1,[&](float u,float v) {return side(x+half*(2*u-1),.80f+.10f*(2*v-1))+V3{0,lift,0};},{0,1,0});
        plate(g,Below,detail ? 1 : 4,1,[&](float u,float v) {return side(x+(half-.05f)*(2*u-1),.80f+.065f*(2*v-1))+V3{0,2.2f*lift,0};},{0,1,0});
    }
}

void decks(Geo g,int detail) {
    const auto lay=[&](float a,float b,const auto& from,int nu,int nv) {
        plate(g,Teak,nu,nv,[&](float u,float v) {const float x=a>0 ? lerp(a,b,along(u)) : lerp(a,b,u),y=lerp(std::min(from(x),beam(x)),beam(x),v); return V3{x,y,deck(x,y)};},Up);
    };
    const auto middle=[](float) {return 0.f;};
    lay(Coach-.02f,Tip,middle,steps(detail,16,3),steps(detail,4));
    lay(Hatch,0,inner,steps(detail,5),1);
    lay(.0001f,Coach-.02f,[](float x) {return inner(x);},steps(detail,16,3),steps(detail,2));
    lay(After,Hatch,[](float) {return Out;},steps(detail,8,2),1);
    lay(Stern,After,middle,steps(detail,3),steps(detail,3));
    plate(g,Rim,steps(detail,8,2),1,[](float u,float v) {const float y=beam(Stern)*u; return V3{Stern,y,lerp(sheer(Stern),deck(Stern,y),v)};},{-1,0,0});
    // A covering board of darker teak and a rail to brace the feet.
    if (detail<2) {
        plate(g,Rim,steps(detail,40),1,[&](float u,float v) {const float x=lerp(Stern,Tip,along(u)),b=beam(x); return on(x,std::max(0.f,b-.15f*v),detail ? .025f : .014f);},Up);
        bar(g,[](float t) {const float x=lerp(Stern+.02f,Tip-.03f,along(t)); return on(x,std::max(.03f,beam(x)-.035f),.030f);},steps(detail,40),.022f,.022f,Rim,detail ? 3 : 5);
    }
    if (detail) return;
    // Planks sprung along the edge. They run out into the king plank or against the coachroof.
    for (int i=1;i<22;++i) {
        const float off=.15f+.095f*float(i);
        const auto stop=[&](float x) {return x>Coach ? .07f : x>Hatch ? inner(x)+.02f : x>After ? Out+.02f : .02f;};
        float start=99;
        for (float x=Stern+.05f;x<Tip;x+=.18f) {
            const bool free=beam(x)-off>stop(x);
            if (free && start>50) start=x;
            if ((!free || x+.18f>=Tip) && start<50) {
                const float a=start,b=x-.18f;
                start=99;
                if (b-a<.4f) continue;
                plate(g,Caulk,std::max(2,int((b-a)/.75f)),1,[&](float u,float v) {const float p=lerp(a,b,u); return on(p,beam(p)-off+.010f*(v-.5f),.0085f);},Up);
            }
        }
    }
    plate(g,Rim,10,1,[](float u,float v) {const float x=lerp(Coach+.05f,8.05f,u); return on(x,.07f*v,.010f);},Up);
    // Hatches over the forepeak, lit from below, cleats, and the windlass.
    for (float x:{5.35f,7.35f}) {
        const float w=x<6 ? .32f : .24f;
        cushion(g,on(x,.5f*w,.02f),{2*w+.10f,w,.05f},.015f,Brushed,1);
        cushion(g,on(x,.5f*(w-.05f),.04f),{2*w,w-.05f,.03f},.012f,Below,1);
    }
    for (float x:{-8.0f,-4.6f,2.2f,7.7f}) cleat(g,on(x,beam(x)-.13f,0),0,.24f,0);
    // Fenders wait in a rack on the after deck.
    for (float y:{.35f,.75f}) fender(g.local(on(-8.0f,y,.14f),0,.5f*Pi),{0,0,.38f},.76f,.12f,Canvas,0);
}

void coachroof(Geo g,int detail) {
    const auto x=[](float u) {return lerp(Hatch,Coach,along(u));};
    const int n=steps(detail,28,5);
    const auto foot=[&](float u) {const float a=x(u),y=inner(a); return V3{a,y,deck(a,y)-.01f};};
    const auto brow=[&](float u) {const float a=x(u),y=.90f*inner(a); return V3{a,y,deck(a,y)+.86f*roof(a)};};
    const auto crown=[&](float u,float v) {const V3 p=brow(u); const float w=1-v; return V3{p.x,p.y*w,p.z+(.14f*roof(p.x)+.05f*sat(roof(p.x)/.3f))*(1-w*w*w)};};
    band(g,Gel,n,foot,brow,{0,1,.2f},detail==0 ? 3 : 1);
    plate(g,Gel,n,steps(detail,6),crown,Up);
    // One long dark window with the cabin aglow behind it.
    const float lift=detail==0 ? .010f : .030f;
    const auto pane=[&](Mat m,float a,float b,float low,float high,float up) {
        plate(g,m,detail ? 4 : 16,1,[&](float u,float v) {
            const float s=lerp(a,b,u);
            float p=0,q=1;
            for (int i=0;i<18;++i) {const float mid=.5f*(p+q); (x(mid)<s ? p : q)=mid;}
            const float taper=1-smooth(1.5f,3.15f,s);
            return lerp(foot(p),brow(p),lerp(.55f-(.55f-low)*taper,.55f+(high-.55f)*taper,v))+V3{0,up,.2f*up};
        },{0,1,.2f});
    };
    pane(Mat{0x10151a,.15f,.35f},-1.55f,3.10f,.28f,.84f,lift);
    if (detail<2) for (int i=0;i<4;++i) pane(Below,-1.45f+.98f*float(i),-.58f+.98f*float(i),.36f,.76f,2.2f*lift);
    if (detail>1) return;
    const auto top=[&](float s,float y,float up) {return V3{s,y,deck(s,.9f*y)+roof(s)+.045f+up};};
    pipe(g,{top(-1.3f,.92f,0),top(-1.2f,.92f,.07f),top(1.8f,.80f,.075f),top(1.95f,.79f,0)},.016f,Rim,detail ? 4 : 7,detail ? 1 : 3);
    if (detail) return;
    for (float s:{.35f,2.35f}) {
        cushion(g,top(s,.18f,.0f),{.62f,.36f,.05f},.015f,Brushed,1);
        cushion(g,top(s,.155f,.02f),{.54f,.31f,.035f},.012f,Below,1);
    }
    // Lines come back from the mast to their clutches.
    constexpr RGB rope[]{0xd43a2c,0xe8e4d6,0x2f6fb5,0xe8e4d6};
    for (int i=0;i<4;++i) {
        const float y=.50f+.07f*float(i);
        pipe(g,{top(1.35f,.22f+.03f*float(i),.03f),top(.9f,y,.02f),top(-1.0f,y,.02f),top(-1.55f,y,.02f)},.009f,Mat{rope[i],.85f},5,2);
    }
    cushion(g,top(-1.05f,.605f,.03f),{.16f,.31f,.07f},.02f,Black,1);
    for (int i=0;i<4;++i) g.beam(top(-1.04f,.50f+.07f*float(i),.07f),top(-.90f,.50f+.07f*float(i),.095f),.035f,.012f,Mat{rope[i],.5f});
    // Solar cells that follow the curve of the roof.
    for (float a:{2.47f,3.05f}) {
        const auto cell=[&](float inset,float up) {return [=](float u,float v) {
            const float s=lerp(a-.52f+inset,a-inset,u),b=.90f*inner(s),w=lerp(.42f+inset,.80f-inset,v),q=1-w;
            return V3{s,b*w,deck(s,b)+.86f*roof(s)+(.14f*roof(s)+.05f*sat(roof(s)/.3f))*(1-(1-q)*(1-q)*(1-q))+up};
        };};
        plate(g,Mat{0x2a3138,.4f,.3f},3,3,cell(0,.008f),Up);
        plate(g,Mat{0x0d1730,.16f,.45f},3,3,cell(.018f,.018f),Up);
        for (float q:{.25f,.5f,.75f}) plate(g,Mat{0x8f9aa6,.4f,.4f},3,1,[&](float u,float v) {return cell(.018f,.026f)(q+.006f*(v-.5f),u);},Up);
    }
    // Cowl vents ahead of the mast.
    const V3 cowl=top(1.78f,.40f,-.02f);
    cushion(g,cowl+Up*.05f,{.26f,.20f,.12f},.03f,Rim,1);
    sweep(g,{{cowl+V3{-.03f,0,.10f},.045f,.045f},{cowl+V3{-.03f,0,.20f},.050f,.050f},{cowl+V3{.03f,0,.28f},.075f,.075f},{cowl+V3{.10f,0,.29f},.095f,.095f}},Chrome,14,3,0,{0,1,0});
    g.tube(cowl+V3{.101f,0,.29f},cowl+V3{.104f,0,.29f},.082f,Mat{0x7a1f1a,.6f},14);
}

void winch(Geo g,V3 p,float size,int detail) {
    const int s=detail ? 7 : 16;
    g.cone(p,p+Up*.05f*size,.085f*size,.078f*size,Chrome,s);
    g.cone(p+Up*.05f*size,p+Up*.13f*size,.062f*size,.058f*size,Brushed,s,false);
    g.cone(p+Up*.13f*size,p+Up*.17f*size,.060f*size,.082f*size,Chrome,s);
    if (detail) return;
    g.tube(p+Up*.17f*size,p+Up*.19f*size,.03f*size,Black,8);
    // Three turns of the sheet around the drum, and the handle left in its socket.
    for (int i=0;i<3;++i) g.torus(p+Up*(.070f+.017f*float(i))*size,Up,.067f*size,.0075f*size,Mat{0x2f6fb5,.85f},12,3);
    g.beam(p+Up*.20f*size,p+V3{.17f*size,0,.21f*size},.022f*size,.014f*size,Chrome);
    g.tube(p+V3{.17f*size,0,.21f*size},p+V3{.17f*size,0,.30f*size},.016f*size,Black,8);
}

// What one sees through the open companionway: steps down into a saloon in warm light.
void below(Geo half,Geo g,Mat accent,float gap,float sill,float lintel) {
    constexpr Mat Veneer{0xa5713f,.45f,0,.32f}, Boards{0x7a4c29,.5f,0,.22f}, Lining{0xf0e2c4,.8f,0,.55f};
    constexpr float End=.45f, Low=.02f, High=1.70f, Wide=1.02f;
    const Mat hide{accent.color,.7f,0,.16f};
    half.quad({Hatch,0,Low},{Hatch,Wide,Low},{End,Wide,Low},{End,0,Low},Boards);
    half.quad({End,0,High},{End,Wide,High},{Hatch,Wide,High},{Hatch,0,High},Lining);
    half.quad({End,Wide,Low},{Hatch,Wide,Low},{Hatch,Wide,High},{End,Wide,High},Veneer);
    half.quad({End,0,Low},{End,Wide,Low},{End,Wide,High},{End,0,High},Veneer);
    half.quad({Hatch+.002f,0,lintel},{Hatch+.002f,gap,lintel},{Hatch+.25f,gap,High},{Hatch+.25f,0,High},Lining);
    for (float x:{-.9f,-.2f}) half.box({x,.55f,High-.012f},{.30f,.10f,.02f},Lamp);
    cushion(half,{-.55f,.78f,.44f},{1.7f,.44f,.14f},.04f,hide,1);
    cushion(half,{-.55f,.95f,.74f},{1.7f,.12f,.44f},.04f,hide,1);
    half.box({-.55f,.80f,.20f},{1.7f,.42f,.34f},Veneer);
    half.box({-.55f,.985f,1.30f},{1.7f,.06f,.03f},Boards);
    for (int i=0;i<9;++i) half.box({-1.2f+.075f*float(i),.955f,1.41f},{.05f,.10f,.17f+.02f*float(i%3)},Mat{i%3==0 ? RGB(0x8a2f28) : i%3==1 ? RGB(0x2f5068) : RGB(0xcdbb8c),.7f,0,.15f});
    // The door to the forward cabin, and a chart of the harbour beside it.
    g.box({End-.015f,0,.86f},{.03f,.56f,1.62f},Boards);
    g.box({End-.035f,.20f,.86f},{.03f,.04f,.10f},Brushed);
    half.box({End-.02f,.66f,1.22f},{.02f,.40f,.30f},Mat{0xbfd6d2,.6f,0,.35f});
    // Four steps between their stringers.
    for (int i=0;i<4;++i) g.box({Hatch+.12f+.15f*float(i),0,.76f-.20f*float(i)},{.17f,.50f,.03f},Boards);
    half.beam({Hatch+.04f,.265f,.84f},{Hatch+.70f,.265f,Low},.12f,.03f,Veneer);
    // Frame, threshold and the two doors, hooked back against the bulkhead.
    half.box({Hatch-.01f,gap+.025f,.5f*(Sole+lintel)},{.07f,.05f,lintel-Sole+.06f},Rim);
    g.box({Hatch-.01f,0,sill},{.09f,2*gap,.035f},Rim);
    g.box({Hatch-.01f,0,lintel+.022f},{.07f,2*gap,.05f},Rim);
    Geo leaf=half.local({Hatch-.028f,gap+.215f,.5f*(sill+lintel)+.02f});
    leaf.box({0,0,0},{.024f,.30f,.80f},Teak);
    for (int i=0;i<7;++i) leaf.beam({-.018f,-.10f,-.26f+.085f*float(i)},{-.018f,.10f,-.26f+.085f*float(i)},.018f,.030f,Rim);
    for (float z:{-.30f,.30f}) leaf.tube({-.012f,-.155f,z-.03f},{-.012f,-.155f,z+.03f},.010f,Brushed,6);
}

void cockpit(Watercraft& out,Geo half,Geo g,Mat accent,int detail) {
    const int n=steps(detail,10,2);
    const auto high=[](float x) {return deck(x,Out)+.27f*smooth(After,After+1.5f,x)+.02f;};
    const auto x=[](float u) {return lerp(After,Hatch,u);};
    band(half,Gel,n,[&](float u) {return V3{x(u),Out,deck(x(u),Out)-.01f};},[&](float u) {return V3{x(u),Out-.03f,high(x(u))};},{0,1,0});
    band(half,Gel,n,[&](float u) {return V3{x(u),Out-.03f,high(x(u))};},[&](float u) {return V3{x(u),In,high(x(u))};},Up);
    band(half,Gel,n,[&](float u) {return V3{x(u),In,high(x(u))};},[&](float u) {return V3{x(u),In,Sole-.01f};},{0,-1,0});
    plate(half,Teak,n,1,[&](float u,float v) {return V3{x(u),In*v,Sole};},Up);
    plate(half,Gel,1,1,[&](float u,float v) {const float y=Out*u; return V3{After,y,lerp(Sole,deck(After,y)+.01f,v)};},{1,0,0});
    // The bulkhead ends with the curve of the coachroof. Up close the way below is an opening in it.
    const float gap=detail ? 0.f : .31f,sill=.95f,lintel=1.84f;
    const auto brow=[&](float y) {const float u=y/Out,w=std::min(1.f,u/.9f); return lerp(deck(Hatch,.9f*Out)+.44f+.12f*(1-w*w*w),high(Hatch),sat(10*u-9));};
    plate(half,Gel,detail ? 5 : 9,2,[&](float u,float v) {const float y=lerp(gap,Out,u); return V3{Hatch,y,lerp(Sole,brow(y),v)};},{-1,0,0});
    if (detail) {
        g.box({Hatch-.035f,0,1.42f},{.02f,.72f,1.02f},Rim);
        g.box({Hatch-.047f,0,1.42f},{.02f,.62f,.94f},Below);
    } else {
        plate(half,Gel,1,1,[&](float u,float v) {return V3{Hatch,gap*u,lerp(Sole,sill,v)};},{-1,0,0});
        plate(half,Gel,3,1,[&](float u,float v) {return V3{Hatch,gap*u,lerp(lintel,brow(gap*u),v)};},{-1,0,0});
        below(half,g,accent,gap,sill,lintel);
        // Instruments beside it, and the engine panel.
        for (float y:{.86f,1.10f}) gauge(half,{Hatch-.012f,y,1.60f},{-1,0,0},.075f,0xffb35a,0);
        for (float s:{-1.f,1.f}) {
            cushion(g,{Hatch-.014f,s*.98f,1.42f},{.03f,.30f,.09f},.008f,Black,1);
            for (int i=0;i<4;++i) g.box({Hatch-.034f,s*.98f-.09f+.06f*float(i),1.42f},{.012f,.026f,.026f},i==1 ? lit(0x3cf08c,2) : Brushed);
        }
    }
    if (detail>1) {
        half.box({-3.55f,.97f,1.02f},{2.9f,.50f,.42f},Teak);
        return;
    }
    // Benches with their cushions, and a table between them.
    half.box({-3.55f,.975f,.99f},{2.90f,.49f,.38f},Gel);
    half.box({-3.55f,.975f,1.19f},{2.94f,.51f,.03f},Teak);
    cushion(half,{-3.55f,.985f,1.245f},{2.80f,.44f,.09f},.035f,accent,detail ? 0 : 2);
    cushion(half,{-3.55f,1.20f,1.44f},{2.80f,.08f,.26f},.035f,accent,detail ? 0 : 2);
    if (!detail) {
        for (float s:{-4.48f,-3.55f,-2.62f}) half.box({s,.985f,1.2925f},{.010f,.42f,.005f},Canvas);
        for (float y=.10f;y<1.15f;y+=.10f) half.box({-4.75f,y,Sole+.003f},{5.55f,.009f,.010f},Caulk);
        for (float y:{.80f,.88f,.96f,1.04f,1.12f,1.20f}) half.box({-3.55f,y,1.2062f},{2.94f,.006f,.004f},Caulk);
        pipe(half,{{-2.2f,.72f,.98f},{-2.4f,.715f,.92f},{-2.6f,.72f,.98f}},.008f,Canvas,5,3);
    }
    cushion(g,{-3.45f,0,1.42f},{1.55f,.26f,.05f},.02f,Rim,detail ? 0 : 1);
    for (float s:{-1.f,1.f}) cushion(g,{-3.45f,s*.26f,1.405f},{1.50f,.25f,.03f},.012f,Teak,detail ? 0 : 1);
    g.box({-3.45f,0,1.10f},{.95f,.13f,.62f},Gel);
    if (!detail) {
        g.tube({-3.2f,.06f,1.445f},{-3.2f,.06f,1.56f},.04f,Lamp,10);
        for (V2 p:{V2{-3.75f,.20f},{-3.05f,-.22f}}) g.cone({p.x,p.y,1.42f},{p.x,p.y,1.52f},.018f,.032f,Mat{0xd9e6ea,.1f},8);
        for (float s:{-1.f,1.f}) half.box({-3.55f+s*1.2f,.726f,.86f},{.30f,.02f,.025f},Lamp);
    }

    // Two wheels aft, each on its pedestal with a plotter ahead of it.
    const float hand=.70f,helm=-6.20f;
    const V3 hub{helm+.52f,hand,Sole+.98f};
    for (float s:{-1.f,1.f}) {
        const V3 h{hub.x,s*hand,hub.z};
        sweep(g,{{{h.x+.16f,h.y,Sole},.15f,.13f},{{h.x+.16f,h.y,Sole+.5f},.10f,.09f},{{h.x+.14f,h.y,Sole+1.0f},.13f,.12f},{{h.x+.12f,h.y,Sole+1.16f},.10f,.06f}},Gel,detail ? 6 : 12,detail ? 1 : 3,.3f,{1,0,0});
        g.tube(h,h+V3{.12f,0,0},.030f,Chrome,detail ? 5 : 10);
        plotter(g.local({h.x+.035f,h.y,Sole+1.20f},Pi,.28f),{.30f,.18f},s>0 ? 0 : 2,detail);
        if (!detail) {
            // The compass under its dome, its card alight, and to starboard the throttle.
            g.tube({h.x+.17f,h.y,Sole+1.19f},{h.x+.17f,h.y,Sole+1.225f},.066f,Chrome,18);
            g.tube({h.x+.17f,h.y,Sole+1.225f},{h.x+.17f,h.y,Sole+1.232f},.054f,Mat{0x10161b,.3f,0,.2f},18);
            for (int k=0;k<8;++k) {const V2 d=dir(Tau*float(k)/8); g.beam({h.x+.17f+.030f*d.x,h.y+.030f*d.y,Sole+1.236f},{h.x+.17f+.046f*d.x,h.y+.046f*d.y,Sole+1.236f},.006f,.003f,k ? lit(0xffb35a,1.6f) : lit(0xff4a30,2.4f));}
            if (s>0) {
                g.tube({h.x+.13f,h.y+.10f,Sole+.80f},{h.x+.13f,h.y+.15f,Sole+.80f},.045f,Chrome,14);
                g.beam({h.x+.13f,h.y+.145f,Sole+.80f},{h.x+.09f,h.y+.155f,Sole+.99f},.022f,.014f,Chrome);
                g.ellipsoid({h.x+.085f,h.y+.155f,Sole+1.005f},{.024f,.024f,.028f},Mat{0xa8241c,.35f},10,6);
            }
            pipe(g,{{h.x+.20f,h.y-.15f,Sole+.85f},{h.x+.22f,h.y-.13f,Sole+1.33f},{h.x+.22f,h.y+.13f,Sole+1.33f},{h.x+.20f,h.y+.15f,Sole+.85f}},.013f,Chrome,7,3);
        }
        Mesh wheel;
        Geo w{wheel};
        w.torus({},{1,0,0},.42f,.017f,Rim,detail ? 14 : 36,detail ? 4 : 8);
        w.tube({-.03f,0,0},{.03f,0,0},.045f,Chrome,detail ? 6 : 14);
        for (int i=0;i<5;++i) {const V2 d=dir(Tau*(.25f+float(i)/5)); w.tube({0,d.x*.03f,d.y*.03f},{0,d.x*.41f,d.y*.41f},.010f,Chrome,detail ? 3 : 6,false);}
        out.parts.push_back({Watercraft::Moves::Wheel,h,std::move(wheel),s});
    }
    Crew c;
    c.hip={-.06f,0,.955f};
    c.chest={.0f,0,1.445f};
    c.hand={V3{.52f,-.32f,1.25f},V3{.52f,.32f,1.25f}};
    c.foot={V3{-.16f,-.17f,0},V3{.05f,.16f,0}};
    c.suit=0x24384f;
    c.vest=0xe8e4da;
    Mesh man;
    crew(Geo{man},c,detail);
    out.parts.push_back({Watercraft::Moves::Crew,{helm,hand,Sole},std::move(man)});
    // Winches on the coamings, and friends on the benches.
    for (float s:{-5.2f,-2.35f}) winch(half,{s,.5f*(In+Out)-.01f,high(s)},1.25f,detail);
    if (detail) return;
    struct Guest {V3 seat; float yaw; RGB suit,vest;};
    for (const Guest& sat:{Guest{{-2.7f,.98f,1.29f},-.5f*Pi,0x7c3b34,0xd8d2c2},{{-3.9f,-.98f,1.29f},.5f*Pi,0xe2ddd0,0x3f6480}}) {
        Crew at;
        at.hip={-.03f,0,.10f};
        at.chest={-.12f,0,.57f};
        at.hand={V3{.32f,-.16f,.23f},V3{.30f,.17f,.23f}};
        at.foot={V3{.46f,-.12f,-.49f},V3{.40f,.13f,-.49f}};
        at.suit=sat.suit;
        at.vest=sat.vest;
        at.glance=sat.yaw>0 ? -.5f : .5f;
        crew(g.local(sat.seat,sat.yaw),at,1);
    }
}

void hood(Geo g,Mat accent,int detail) { // Canvas over the way below.
    if (detail>1) return;
    const auto arch=[](float u,float v) {
        const float a=Pi*v,x=lerp(-.55f,-2.15f,u),h=lerp(.12f,.66f,std::sin(.5f*Pi*std::min(1.f,1.35f*u))),w=1.22f;
        const float y=-w*std::copysign(std::pow(std::abs(std::cos(a)),.55f),std::cos(a));
        return V3{x,y,deck(x,.9f*std::abs(y))+(x>Hatch ? roof(x) : .45f)*(1-.25f*std::abs(std::cos(a)))+h*std::pow(std::max(0.f,std::sin(a)),.55f)};
    };
    const int across=detail ? 8 : 22;
    Mat pane=clear(60);
    plate(g,pane,2,across,[&](float u,float v) {return arch(lerp(.10f,.42f,u),lerp(.10f,.90f,v));},{1,0,1});
    cloth(g,accent,detail ? 1 : 4,across,[&](float u,float v) {return arch(lerp(.42f,1.f,u),v);},Up,.008f);
    cloth(g,accent,1,across,[&](float u,float v) {return arch(lerp(0.f,.10f,u),v);},{1,0,1},.008f);
    for (float a:{.04f,.95f}) cloth(g,accent,2,1,[&](float u,float v) {return arch(lerp(.10f,.42f,u),lerp(a<.5f ? 0.f : .90f,a<.5f ? .10f : 1.f,v));},{1,0,.5f},.008f);
    for (float u:{.43f,.99f}) bar(g,[&](float t) {return arch(u,t)-Up*.02f;},across,.012f,.012f,Chrome,detail ? 3 : 6);
}

void rails(Geo half,Geo g,int detail) {
    if (detail>1) return;
    const int s=detail ? 3 : 6;
    const auto edge=[](float x,float up) {return V3{x,std::max(.05f,beam(x)-.075f),deck(x,beam(x))+up};};
    constexpr float posts[]{-7.7f,-6.0f,-4.3f,-2.6f,-.9f,.9f,2.7f,4.5f,6.2f,7.6f};
    for (std::size_t i=0;i<std::size(posts);++i) {
        half.tube(edge(posts[i],0),edge(posts[i],.66f),.013f,Chrome,s);
        if (i) for (float z:{.34f,.65f}) half.tube(edge(posts[i-1],z),edge(posts[i],z),.0055f,Wire,detail ? 3 : 4,false);
    }
    for (float z:{.34f,.67f}) {
        pipe(half,{edge(7.6f,z),edge(8.4f,z+.01f),{9.05f,.17f,deck(Tip,0)+z+.02f},{9.18f,0,deck(Tip,0)+z+.03f}},.014f,Chrome,s,detail ? 1 : 4);
        pipe(half,{edge(-7.7f,z),{-8.45f,1.92f,deck(Stern,1.9f)+z},{-8.55f,1.55f,deck(Stern,1.5f)+z},{-8.55f,.55f,deck(Stern,.5f)+z}},.014f,Chrome,s,detail ? 1 : 4);
    }
    half.tube(edge(8.55f,0),edge(8.55f,.68f),.013f,Chrome,s);
    for (float y:{.55f,1.55f}) half.tube({-8.55f,y,deck(Stern+.1f,y)},{-8.55f,y,deck(Stern,y)+.67f},.013f,Chrome,s);
    // A gate of rope between them and a ladder folded on the transom.
    if (!detail) {
        for (float y:{-.18f,.18f}) g.tube({-8.69f,y,.42f},{-8.69f,y,1.42f},.015f,Chrome,6);
        for (int i=0;i<4;++i) g.box({-8.70f,0,.52f+.24f*float(i)},{.05f,.36f,.03f},Teak);
    }
    // The ring in its horseshoe, and the outboard bracket of a raft canister.
    g.torus({-8.50f,1.18f,1.78f},{1,0,.1f},.23f,.055f,Mat{0xf2c12e,.6f},detail ? 10 : 22,detail ? 4 : 6);
    // Anchor on its roller, and the sprit.
    sweep(g,{{{8.7f,0,1.76f},.10f,.05f},{{9.36f,0,1.80f},.07f,.04f}},Brushed,detail ? 5 : 10,1,.5f);
    if (detail) return;
    // The plough hangs from the roller beside the sprit, its chain runs back to the windlass.
    constexpr float y=.17f;
    for (float d:{-.045f,.045f}) g.beam({8.78f,y+d,1.80f},{9.30f,y+d,1.76f},.012f,.09f,Brushed);
    g.tube({9.27f,y-.05f,1.76f},{9.27f,y+.05f,1.76f},.035f,Black,12);
    pipe(g,{{8.86f,y,1.825f},{9.27f,y,1.80f},{9.42f,y,1.68f},{9.43f,y,1.47f}},.020f,Chrome,8,4);
    const V3 crown{9.46f,y,1.50f},point{9.12f,y,1.10f};
    for (float d:{-1.f,1.f}) {
        const V3 wing{9.40f,y+d*.17f,1.27f},off=unit(cross(point-crown,wing-crown))*.007f;
        g.tri(crown+off,point+off,wing+off,Brushed);
        g.tri(crown-off,wing-off,point-off,Brushed);
        for (auto [a,b]:{std::pair{crown,wing},std::pair{wing,point}}) g.tube(a,b,.009f,Brushed,5);
    }
    g.tube(crown,point,.014f,Brushed,6);
    // Windlass and the links of its chain, laid along the deck.
    const V3 lass=on(8.12f,0,.0f);
    g.cone(lass,lass+Up*.05f,.12f,.11f,Chrome,18);
    g.cone(lass+Up*.05f,lass+Up*.15f,.060f,.075f,Brushed,16);
    for (int i=0;i<12;++i) {
        const V3 p=lerp(lass+V3{.09f,.05f,.055f},{8.80f,y,1.83f},float(i)/11);
        g.torus(p,i%2 ? V3{0,0,1} : V3{0,1,0},.024f,.007f,Chrome,8,3);
    }
}

// The main hangs between mast and boom in the frame of the gooseneck.
V3 mainSail(float s,float t) {
    const float c=section(t,{{0,6.35f},{.3f,5.35f},{.6f,3.95f},{.85f,2.35f},{1,1.05f}});
    return {-.16f-c*s,.055f*c*4*s*(1-s)*(1-.4f*s)*(.35f+.65f*smooth(0,.25f,t)),lerp(.16f,Peak-Boom-.35f*s,t)};
}

void rig(Watercraft& out,Geo half,Geo g,Mat accent,int detail) {
    const float half0=detail>1 ? .025f : .007f;
    const int nu=steps(detail,12,3);
    Mesh mesh;
    Geo b{mesh};
    cloth(b,Sail,nu,steps(detail,30,5),mainSail,{0,1,0},half0);
    sweep(b,{{{-.10f,0,-.04f},.085f,.13f},{{-3.4f,0,-.02f},.095f,.15f},{{-6.55f,0,.02f},.075f,.11f}},Spar,detail==0 ? 12 : 5,detail ? 1 : 3,.35f);
    if (detail<2) {
        const float up=detail ? .022f : .013f;
        for (float t:{.18f,.36f,.54f,.70f,.85f}) cloth(b,Seam,nu,1,[&](float u,float v) {return mainSail(lerp(.02f,.995f,u),t+.012f*u+(detail ? .006f : .0030f)*(v-.5f));},{0,1,0},up);
        // The boat's colour in the head.
        cloth(b,accent,steps(detail,6),steps(detail,3),[](float u,float v) {return mainSail(lerp(.01f,.99f,u),lerp(.925f,.985f,v));},{0,1,0},up);
        // The lazy bag on the boom.
        for (float s:{-1.f,1.f}) plate(b,accent,steps(detail,6),1,[&](float u,float v) {return V3{lerp(-.35f,-6.3f,u),s*(.15f+.06f*std::sin(Pi*u))*(1-.18f*v),.10f+v*lerp(.52f,.26f,u)};},{0,s,0});
        plate(b,accent,1,1,[](float u,float v) {return V3{-.35f,(2*u-1)*(.15f-.027f*v),.10f+.52f*v};},{1,0,0});
        plate(b,accent,1,1,[](float u,float v) {return V3{-6.3f,(2*u-1)*(.15f-.027f*v),.10f+.26f*v};},{-1,0,0});
        b.tube({-1.9f,0,-.14f},{-.12f,0,-1.15f},.035f,Spar,detail ? 4 : 8); // Vang.
        b.tube({-4.4f,0,-.14f},{-4.4f,0,-.26f},.04f,Black,8);
    }
    if (!detail) {
        const auto write=[&](std::string_view line,float x,float z,float size) {
            for (float side:{1.f,-1.f}) for (std::size_t i=0;i<line.size();++i) {
                const float at=x+side*(float(i)-.5f*float(line.size()-1))*size*.6f,t=(z-.16f)/(Peak-Boom-.16f);
                const float c=section(t,{{0,6.35f},{.3f,5.35f},{.6f,3.95f},{.85f,2.35f},{1,1.05f}}),s=(-.16f-at)/c;
                const V3 p=mainSail(s,t),along=unit(mainSail(s-.02f,t)-mainSail(s+.02f,t))*side,rise=unit(mainSail(s,t+.01f)-mainSail(s,t-.01f));
                const V3 n=unit(cross(rise,along));
                b.text(p+n*.022f,along,unit(cross(along,n)),line.substr(i,1),size,Mat{0x26394d,.7f});
            }
        };
        write("PS 18",-2.35f,13.4f,.85f);
        write("SPINDRIFT",-2.9f,2.75f,.52f);
    }
    out.parts.push_back({Watercraft::Moves::Boom,{MastX-.10f,0,Boom},std::move(mesh)});

    // Mast, spreaders and wire.
    const float foot=deck(MastX,0)+roof(MastX)+.03f;
    sweep(g,{{{MastX,0,foot},.105f,.17f},{{MastX,0,14.f},.10f,.16f},{{MastX,0,25.35f},.065f,.10f}},Spar,detail==0 ? 14 : detail==1 ? 6 : 4,detail ? 1 : 3,.1f,{1,0,0});
    const float base=deck(.95f,2.1f),chain=beam(.95f)-.10f;
    if (detail<2) {
        g.cone({MastX,0,foot-.03f},{MastX,0,foot+.10f},.30f,.20f,Gel,detail ? 8 : 18);
        constexpr V2 spread[]{{8.1f,1.28f},{14.2f,1.05f},{20.f,.72f}};
        const float r=detail ? .010f : .007f;
        V3 last{.95f,chain,base};
        for (const V2& s:spread) {
            const V3 tip{MastX-.42f*s.y,s.y,s.x+.05f};
            blade(half,{{{MastX+.05f,.08f,s.x},.20f,.04f,{0,0,1}},{tip+V3{.05f,0,0},.10f,.025f,{0,0,1}}},Spar,std::max(1,detail));
            half.tube(last,tip,r,Wire,detail ? 3 : 4,false);
            half.tube(tip,{MastX,.07f,std::min(24.5f,s.x+5.6f)},.8f*r,Wire,3,false);
            last=tip;
        }
        half.tube(last,{MastX,.05f,24.9f},r,Wire,detail ? 3 : 4,false);
        half.tube({.35f,chain,base},{MastX,.08f,7.9f},r,Wire,3,false);
        // Split backstay, flicker clear of the leech.
        g.tube({MastX-.08f,0,25.25f},{-7.35f,0,5.2f},r,Wire,3,false);
        half.tube({-7.35f,0,5.2f},{-8.5f,1.72f,deck(Stern+.1f,1.7f)},r,Wire,3,false);
        g.tube({MastX,0,25.3f},{MastX,0,25.42f},.05f,lit(0xfff0d0,4),detail ? 4 : 8);
        g.beam({MastX-.02f,0,25.42f},{MastX+.45f,0,25.62f},.012f,.012f,Black);
        g.tube({MastX-.05f,.04f,25.35f},{MastX-.05f,.04f,25.98f},.006f,Black,3);
        for (float s:{-1.f,1.f}) g.box({MastX,s*.55f,8.02f},{.05f,.16f,.03f},Lamp); // Deck light under the spreaders.
        cushion(g,{MastX+.35f,0,10.4f},{.50f,.52f,.22f},.09f,Gel,detail ? 0 : 2);
        g.beam({MastX+.10f,0,10.3f},{MastX+.35f,0,10.3f},.08f,.05f,Spar);
    }

    // Jib on its stay, with a rounded foot and the colour along its leech.
    const V3 tack{8.72f,0,deck(8.7f,0)+.30f},top{MastX+.14f,0,23.0f};
    const auto jib=[&](float s,float t) {
        const V3 l=lerp(tack,top,t);
        const float c=lerp(6.70f,.12f,t);
        return V3{l.x-c*s,.095f*c*4*s*(1-s)*(1-.35f*s)+.10f*s*(1-t),l.z+.38f*s*(1-t)-.22f*std::sin(Pi*s)*(1-t)*(1-t)};
    };
    cloth(g,Sail,nu,steps(detail,26,5),jib,{0,1,0},half0);
    if (detail<2) {
        const float up=detail ? .022f : .013f;
        for (float t:{.2f,.4f,.6f,.8f}) cloth(g,Seam,nu,1,[&](float u,float v) {return jib(lerp(.01f,.95f,u),t+(detail ? .005f : .0026f)*(v-.5f));},{0,1,0},up);
        cloth(g,accent,2,steps(detail,20),[&](float u,float v) {return jib(lerp(.955f,1.f,u),lerp(.0f,.94f,v));},{0,1,0},up);
        g.tube({8.74f,0,deck(8.7f,0)},tack+Up*.02f,.06f,Black,detail ? 5 : 12);
        g.tube(tack-Up*.12f,tack-Up*.04f,.12f,Brushed,detail ? 6 : 16);
        g.tube(tack,top+V3{-.02f,0,.12f},.016f,Spar,detail ? 3 : 5,false);
    }
    // The gennaker, rolled up on its own line from the sprit to the masthead.
    const V3 low{9.28f,0,2.0f},high{MastX+.16f,0,24.9f};
    const auto roll=[&](float t) {return lerp(low,high,t);};
    const int s=detail==0 ? 9 : detail==1 ? 5 : 3;
    sweep(g,{{roll(.015f),.022f,.022f},{roll(.05f),.060f,.060f},{roll(.25f),.105f,.105f},{roll(.55f),.085f,.085f},{roll(.93f),.040f,.040f},{roll(.985f),.015f,.015f}},accent,s,detail ? 1 : 4,0,{0,1,0});
    if (detail<2) {
        g.tube(low-Up*.20f,low+Up*.02f,.055f,Black,detail ? 5 : 12);
        g.tube(low-Up*.10f,low-Up*.05f,.11f,Brushed,detail ? 6 : 16);
        g.tube(roll(0),roll(1),.010f,Wire,3,false);
    }
    if (!detail) bar(g,[&](float t) { // The edge of the cloth winds around it.
        const float a=34*t,r=.012f+section(t,{{0,.03f},{.05f,.066f},{.25f,.107f},{.55f,.087f},{1,.04f}});
        return roll(lerp(.03f,.95f,t))+V3{.6f*r*std::cos(a),r*std::sin(a),.4f*r*std::cos(a)};
    },96,.010f,.010f,Sail,3);
}

void below(Watercraft& out,Geo g,int detail) {
    // Fin and bulb, the saildrive and the rudder.
    blade(g,{{{1.25f,0,-.45f},2.05f,.24f,{0,1,0}},{{.95f,0,-1.5f},1.60f,.18f,{0,1,0}},{{.70f,0,-2.72f},1.30f,.14f,{0,1,0}}},Antifoul,detail,2);
    sweep(g,{{{1.75f,0,-2.82f},.02f,.02f},{{1.45f,0,-2.82f},.20f,.17f},{{.5f,0,-2.82f},.31f,.25f},{{-.7f,0,-2.82f},.20f,.16f},{{-1.55f,0,-2.82f},.02f,.02f}},Antifoul,detail==0 ? 16 : 6,detail ? 1 : 4);
    const V3 shaft=hullOf(Vessel::Spindrift).screw;
    blade(g,{{{shaft.x+.42f,0,-.10f},.36f,.12f,{0,1,0}},{{shaft.x+.40f,0,shaft.z},.34f,.10f,{0,1,0}}},Brushed,std::max(1,detail));
    g.ellipsoid({shaft.x+.26f,0,shaft.z},{.24f,.085f,.085f},Brushed,detail ? 6 : 12,detail ? 3 : 6);
    Mesh turning;
    screw(Geo{turning},.25f,3,Bronze,detail);
    out.parts.push_back({Watercraft::Moves::Screw,shaft,std::move(turning)});
    Mesh steer;
    Geo r{steer};
    r.tube({0,0,.35f},{0,0,-.1f},.05f,Brushed,detail ? 5 : 10);
    blade(r,{{{.20f,0,-.02f},.66f,.11f,{0,1,0}},{{.16f,0,-1.1f},.56f,.09f,{0,1,0}},{{.10f,0,-2.15f},.38f,.05f,{0,1,0}}},Antifoul,detail,2);
    out.parts.push_back({Watercraft::Moves::Rudder,{-7.98f,0,.02f},std::move(steer)});
}

void names(Geo g,Mat paint,int detail) {
    if (detail>1) return;
    for (float s:{-1.f,1.f}) {
        V3 p=side(8.55f,1.42f);
        sideLight(g,{p.x,s*(p.y+.012f),p.z},s*.32f,s<0 ? 0xff3424 : 0x3cf08c,detail);
    }
    g.tube({-8.60f,-.9f,1.37f},{-8.60f,-.9f,1.42f},.030f,lit(0xfff0d0,4),detail ? 4 : 10);
    if (!detail) for (float z:{1.355f,1.42f}) g.tube({-8.60f,-.9f,z},{-8.60f,-.9f,z+.02f},.036f,Black,10);
    if (!detail) for (float x:{7.35f,1.9f,-4.2f}) { // Outlets just above the water, each in its ring.
        const V3 p=side(x,.30f),q=side(x+.02f,.30f),n=unit(V3{-(q.y-p.y),q.x-p.x,0});
        for (float s:{-1.f,1.f}) {
            const V3 c{p.x,s*p.y,p.z},o{n.x,s*n.y,0};
            g.tube(c-o*.01f,c+o*.012f,.035f,Chrome,14);
            g.tube(c+o*.012f,c+o*.016f,.022f,Dark,12);
        }
    }
    const bool pale=(paint.color>>8&255)>120;
    const Mat ink=pale ? Mat{0x26394d,.45f} : Mat{0xf1eee2,.45f};
    // Ensign on a staff over the quarter.
    const V3 staff{-8.5f,-1.2f,deck(Stern+.1f,1.2f)};
    g.tube(staff,staff+V3{-.32f,0,1.35f},.013f,Rim,detail ? 3 : 6);
    cloth(g,Mat{0x1b3a6b,.8f},detail ? 2 : 6,1,[&](float u,float v) {return staff+V3{-.31f+.10f*v-.72f*u,.07f*std::sin(6*u)*u,1.32f-.42f*v-.16f*u*u};},{0,1,0},.003f);
    if (detail) return;
    for (float s:{-1.f,1.f}) lettering(g,"SPINDRIFT",-5.6f,.27f,ink,s,[](float x,float up) {return side(x,.80f+up);});
    for (float s:{-1.f,1.f}) g.text({Stern-.012f,s*1.12f,.98f},{0,1,0},Up,s<0 ? "SPINDRIFT" : "PORT SABLE",.17f,ink);
}

} // namespace

void spindrift(Watercraft& out,Mat paint,int detail) {
    // White boats get navy canvas, the others wear their own colour.
    const bool pale=(paint.color>>16&255)>200 && (paint.color>>8&255)>200;
    const Mat accent=pale ? Mat{0x24405f,.6f} : Mat{paint.color,.55f,.05f};
    Geo g{out.body};
    Mesh right;
    Geo half{right};
    hullShell(half,paint,accent,detail);
    decks(half,detail);
    coachroof(half,detail);
    cockpit(out,half,g,accent,detail);
    rails(half,g,detail);
    rig(out,half,g,accent,detail);
    mirrorBody(g,right);
    hood(g,accent,detail);
    below(out,g,detail);
    names(g,paint,detail);
}

} // namespace night

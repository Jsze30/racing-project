#include "NSBoatyard.h"

namespace night {
namespace {
using namespace yard;

constexpr Mat Flank{0x55260f,.15f,.04f,0,Surface::Paint}, Board{0x5c2c14,.14f,.04f,0,Surface::Paint}, Plank{0xa05a2a,.16f,.04f,0,Surface::Paint},
              Maple{0xdcb168,.24f}, Gelcoat{0xe9e6dc,.26f}, Hide{0xece8dd,.46f}, Piping{0xcfc9bb,.5f}, Carpet{0x7a2f1a,.9f};
constexpr float Dash=1.25f, Well=-2.45f, Floor=.14f, Tuck=-3.92f, Tip=4.50f, Fore=4.15f;

float beam(float x) {return section(x,{{Tuck,.97f},{-3,1.10f},{-1,1.255f},{.6f,1.285f},{2.2f,1.17f},{3.3f,.86f},{4,.48f},{4.32f,.23f},{Tip,0}});}
float rail(float x) {return section(x,{{Tuck,.60f},{-2.5f,.67f},{0,.79f},{2.5f,.93f},{Tip,1.04f}});}
float along(float u) {return 1-std::pow(1-u,1.55f);}
V3 chine(float u) {
    const float x=lerp(-4.22f,Fore,along(u));
    return {x,section(x,{{-4.22f,1.03f},{-2,1.13f},{0,1.12f},{1.5f,.95f},{3,.48f},{3.8f,.15f},{Fore,0}}),
              section(x,{{-4.22f,-.09f},{-1,-.10f},{1,-.02f},{2.5f,.17f},{3.6f,.40f},{Fore,.55f}})};
}
V3 keel(float u) {
    const float x=lerp(-4.22f,Fore,along(u));
    return {x,0,section(x,{{-4.22f,-.27f},{-1,-.44f},{1.5f,-.41f},{3,-.17f},{3.8f,.24f},{Fore,.55f}})};
}
// The side from the chine to the rail. It rolls inboard aft and hollows out under the bow.
V3 flank(float u,float v) {
    const V3 a=chine(u);
    const float x=lerp(Tuck,Tip,along(u));
    V3 p=lerp(a,V3{x,beam(x),rail(x)},v);
    p.x=lerp(a.x,x,lerp(v,v*v*v,sat(1-3*u)));
    p.y+=4*v*(1-v)*section(x,{{Tuck,.085f},{-1.5f,.05f},{1,.02f},{3,-.05f},{4.1f,-.03f},{Tip,0}});
    return p;
}
float deck(float x,float y) {
    const float w=sat(std::abs(y)/std::max(.02f,beam(x)));
    return rail(x)+(1-w*w)*section(x,{{Tuck,.05f},{0,.07f},{2.5f,.10f},{Tip,0}});
}
float opening(float x) {return section(x,{{Well,.70f},{-1.3f,.78f},{-.95f,.93f},{-.2f,1.01f},{.6f,1.01f},{Dash,.90f}});}

void hullShell(Geo g,Mat trim,int detail) {
    const int n=steps(detail,36);
    // Bottom, white boot, coloured stripe, a white line, then nothing but varnish.
    const auto white=[](float u) {return lerp(.21f,.03f,smooth(0,.95f,u));};
    const auto stripe=[&](float u) {return white(u)+lerp(.16f,.10f,u);};
    const auto line=[&](float u) {return stripe(u)+.03f;};
    const auto part=[&](Mat m,int across,const auto& a,const auto& b) {
        plate(g,m,n,across,[&](float u,float v) {return flank(u,lerp(a(u),b(u),v));},{0,1,0});
    };
    const auto none=[](float) {return 0.f;};
    const auto full=[](float) {return 1.f;};
    plate(g,Gelcoat,n,steps(detail,4),[](float u,float v) {return lerp(keel(u),chine(u),v);},{0,.3f,-1});
    part(Gelcoat,steps(detail,2),none,white);
    part(trim,steps(detail,2),white,stripe);
    if (detail<2) part(Gelcoat,1,stripe,line);
    if (detail<2) part(Flank,steps(detail,8),line,full);
    else part(Flank,2,stripe,full);
    // The transom rolls up into the aft deck.
    const auto stern=[&](Mat m,int across,float a,float b) {
        plate(g,m,steps(detail,9,2),across,[&](float u,float v) {
            const V3 p=flank(0,lerp(a,b,v));
            return V3{p.x-.03f*(1-u*u),p.y*u,p.z+.05f*(1-u*u)*smooth(.6f,1,lerp(a,b,v))};
        },{-1,0,.1f});
    };
    const float w=white(0),s=stripe(0);
    plate(g,Gelcoat,steps(detail,9,2),1,[&](float u,float v) {
        const V3 c=chine(0);
        return V3{c.x-.03f*(1-u*u),c.y*u,lerp(lerp(keel(0).z,c.z,u),c.z,v)};
    },{-1,0,0});
    plate(g,Gelcoat,steps(detail,9,2),1,[](float u,float v) { // The hollow of the transom, closed from below.
        const V3 c=chine(0);
        return V3{c.x-.03f*(1-u*u)*v,c.y*u,lerp(keel(0).z,c.z,u)};
    },-Up);
    stern(Gelcoat,1,0,w);
    stern(trim,1,w,s);
    stern(Gelcoat,1,s,s+.03f);
    stern(Flank,steps(detail,10,2),s+.03f,1);
    if (detail>1) return;
    // Spray rail on the chine, and the rub rail that ends under the cutwater.
    bar(g,[](float t) {return chine(lerp(.02f,.97f,t))+V3{0,.004f,0};},n,.014f,.008f,Gelcoat,detail ? 3 : 4);
    bar(g,[](float t) {return flank(t,1)+V3{0,.004f,-.012f};},n,.019f,.016f,Chrome,detail ? 4 : 6);
    // Chrome along the stem, broad where it wraps the bow.
    plate(g,Chrome,steps(detail,9),steps(detail,6),[](float u,float v) {
        const V3 p=flank(lerp(lerp(.94f,.865f,v*v),1.f,u),v);
        return p+V3{.012f*u,.009f+.004f*u,0}-V3{0,(.013f)*smooth(.93f,1,u),0};
    },{0,1,0});
    plate(g,Chrome,steps(detail,8),steps(detail,5),[](float u,float v) {
        const float x=lerp(4.20f+.10f*(1-v)*(1-v),Tip+.012f,u),y=v*std::max(0.f,beam(std::min(x,Tip))+.010f);
        return V3{x,y,deck(std::min(x,Tip),y)+.012f};
    },Up);
}

// Straight planks with pale seams between them, cut off where the covering boards begin.
void planking(Geo g,float from,float to,float edge,int detail) {
    const auto wide=[&](float x) {return beam(x)-edge;};
    const auto end=[&](float y) { // Where the covering board meets this line, looking forward.
        if (wide(to)>=y) return to;
        float a=from,b=to;
        for (int i=0;i<24;++i) {const float m=.5f*(a+b); (wide(m)>y ? a : b)=m;}
        return a;
    };
    const auto start=[&](float y) {
        if (wide(from)>=y) return from;
        float a=from,b=.5f*(from+to);
        for (int i=0;i<24;++i) {const float m=.5f*(a+b); (wide(m)>y ? b : a)=m;}
        return b;
    };
    const float lift=.009f,most=wide(from<0 ? to : from);
    const auto strip=[&](Mat m,float y0,float y1,float up) {
        const float a0=start(y0),a1=start(y1),b0=end(y0),b1=end(y1);
        plate(g,m,steps(detail,12),1,[&](float u,float v) {
            const float y=lerp(y0,y1,v),x=lerp(lerp(a0,a1,v),lerp(b0,b1,v),u);
            return V3{x,y,deck(x,y)+up};
        },Up);
    };
    const int planks=detail ? 4 : 10;
    const float king=.10f,seam=detail ? .016f : .009f,step=(most-king)/float(planks);
    Rng tone{77};
    for (int i=0;i<planks;++i) {
        const float a=king+step*float(i);
        Mat wood=Plank;
        wood.color=tint(wood.color,tone.range(.88f,1.12f));
        strip(Maple,a,a+seam,lift);
        strip(wood,a+seam,a+step,lift);
    }
}

void decks(Geo g,int detail) {
    const auto part=[&](Mat m,float a,float b,int nu,int nv,const auto& in,const auto& out) {
        plate(g,m,nu,nv,[&](float u,float v) {
            const float x=a>0 ? lerp(a,b,along(u)) : lerp(a,b,u),y=lerp(in(x),out(x),v),across=y/std::max(.01f,beam(x));
            const float back=a==Tuck ? .03f*(1-across*across)*(1-u) : 0;
            return V3{x-back,y,deck(x,y)};
        },Up);
    };
    if (detail>1) { // From afar the planks are bands of the deck itself, so nothing lies on top of it.
        const auto middle=[](float) {return 0.f;};
        const auto king=[](float x) {return std::min(.10f,beam(x));};
        const auto edge=[&](float x) {return std::max(king(x),beam(x)-.17f);};
        const auto rows=[&](float a,float b,int nu,Mat wood) {
            part(Board,a,b,nu,1,middle,king);
            part(wood,a,b,nu,1,king,edge);
            part(Board,a,b,nu,1,edge,beam);
        };
        rows(Dash,1.50f,1,Board);
        rows(1.50f,Tip,5,Plank);
        rows(Tuck,-3.72f,1,Board);
        rows(-3.72f,Well-.12f,1,Plank);
        rows(Well-.12f,Well,1,Board);
        part(Board,Well,Dash,4,1,opening,beam);
        return;
    }
    const auto lay=[&](float a,float b,bool open,int nu,int nv) {
        part(Board,a,b,nu,nv,[&](float x) {return open ? opening(x) : 0.f;},beam);
    };
    lay(Dash,Tip,false,steps(detail,22),steps(detail,6));
    lay(Well,Dash,true,steps(detail,18),steps(detail,3));
    lay(Tuck,Well,false,steps(detail,8),steps(detail,6));
    planking(g,1.50f,4.2f,.17f,detail);
    planking(g,-3.72f,Well-.12f,.17f,detail);
}

// Half of the screen in plan, from the middle of the bow side to its end beside the seats.
V3 foot(float t) {
    const float a=t*Pi/2,x=.36f+1.24f*std::pow(std::max(0.f,std::cos(a)),.72f),y=1.075f*std::pow(std::max(0.f,std::sin(a)),.80f);
    return {x,y,deck(x,y)+.012f};
}
V3 brow(float t) {
    const V3 p=foot(t);
    const float a=t*Pi/2;
    return {p.x-.46f*std::cos(a*.92f)-.05f,p.y*lerp(.90f,.965f,t),lerp(1.495f,p.z+.10f,std::pow(t,2.6f))};
}

void screen(Geo g,int detail) {
    const int n=steps(detail,20,4);
    Mat pane=clear(46);
    pane.color=0x16302a;
    plate(g,pane,n,steps(detail,5),[](float u,float v) {return lerp(foot(u),brow(u),v);},{1,.5f,.3f});
    const int sides=detail==0 ? 9 : detail==1 ? 5 : 3;
    const float r=detail>1 ? .022f : .016f;
    bar(g,brow,n,r,r,Chrome,sides);
    if (detail>1) return;
    bar(g,foot,n,.014f,.014f,Chrome,sides);
    for (float t:{.30f,1.f}) g.tube(foot(t),brow(t),.013f,Chrome,sides);
    // Stays inside the screen.
    if (!detail) g.tube(brow(.30f),V3{1.10f,.36f,deck(1.10f,.36f)},.008f,Chrome,6);
}

// Leather between two lines, stuffed in ribs.
template<class P> void ribbed(Geo g,Mat m,int ribs,int across,const P& p,V3 out,float deep,int detail) {
    const int n=detail==0 ? ribs*4 : detail==1 ? ribs : std::max(2,ribs/3);
    plate(g,m,n,steps(detail,across),[&](float u,float v) {
        return p(u,v)+unit(out)*(detail ? 0.f : deep*std::sqrt(std::abs(std::sin(Pi*float(ribs)*u))));
    },out);
}

void lounge(Geo half,Geo g,Mat trim,int detail) {
    const Mat accent{trim.color,.48f};
    const int n=steps(detail,16),sides=detail==0 ? 8 : detail==1 ? 5 : 3;
    // Lining from the deck to the floor, and the floor.
    plate(half,Hide,n,1,[](float u,float v) {
        const float x=lerp(Well,Dash,u),y=opening(x);
        return V3{x,y,lerp(deck(x,y),Floor-.01f,v)};
    },{0,-1,0});
    plate(half,Carpet,n,1,[](float u,float v) {const float x=lerp(Well,Dash,u); return V3{x,opening(x)*v,Floor};},Up);
    half.quad({Well,0,.72f},{Well,.70f,.70f},{Well,.70f,Floor},{Well,0,Floor},Dark);
    if (detail<2) bar(half,[](float t) {const float x=lerp(-.70f,1.0f,t),y=opening(x)-.01f; return V3{x,y,deck(x,y)+.018f};},n,.042f,.036f,Hide,sides);
    // Under the foredeck.
    plate(half,Dark,steps(detail,6),1,[](float u,float v) {const float y=.91f*u; return V3{Dash-.01f,y,lerp(Floor,deck(Dash,y)-.014f,v)};},{-1,0,0});

    // Bench that runs round to the sides, its back higher than the coaming.
    const auto back=[](float t,float z) {
        const float a=t*Pi/2;
        return V3{-.92f+.72f*std::pow(1-std::cos(a),1.5f)-.10f*(z-.5f),.94f*std::pow(std::max(0.f,std::sin(a)),.62f),z};
    };
    ribbed(half,Hide,9,3,[&](float u,float v) {return back(u,lerp(.50f,.93f,v));},{.8f,-.5f,.1f},.016f,detail);
    plate(half,accent,n,steps(detail,3),[&](float u,float v) { // The roll on top.
        const V3 p=back(u,.93f);
        const float a=Pi*v;
        const V3 in=unit(V3{.35f+p.x*-.6f,-p.y,0});
        return p+in*(.055f*std::cos(a)-.055f)+Up*(.05f*std::sin(a));
    },Up);
    plate(half,Hide,n,1,[&](float u,float v) {const V3 p=back(u,.93f),in=unit(V3{.35f+p.x*-.6f,-p.y,0}); return p-in*.11f-Up*(.30f*v);},{-1,.3f,0});
    plate(half,Board,steps(detail,20,5),1,[&](float u,float v) { // Closes the corners between the bench and the side decks.
        const V3 p=back(u,.80f);
        const float x=u<.5f ? -1.06f : lerp(-1.06f,-.18f,2*u-1),y=u<.5f ? 1.86f*u : opening(x)+.01f;
        const V3 q=lerp(p,V3{x,y,0},v);
        return V3{q.x,q.y,deck(q.x,q.y)-.004f};
    },Up);
    if (detail<2) cushion(half,{-.205f,.962f,.70f},{.11f,.13f,.56f},.045f,accent,2-detail); // The bench ends in a post on either side.
    cushion(g,{-.60f,0,.455f},{.56f,1.70f,.15f},.05f,Hide,detail<2 ? 1 : 0);
    if (!detail) for (float y:{-.42f,0.f,.42f}) g.box({-.59f,y,.532f},{.48f,.008f,.006f},Piping);
    g.box({-.66f,0,.26f},{.40f,1.70f,.25f},Hide);

    // Sun bed over the engines, in a frame of the accent colour.
    half.quad({Well,0,.70f},{-.98f,0,.74f},{-.98f,.92f,.74f},{Well,.72f,.70f},Dark);
    cushion(g,{-1.72f,0,.775f},{1.30f,1.26f,.13f},.045f,Hide,detail<2 ? 1 : 0);
    if (detail<2) {
        for (float s:{-1.f,1.f}) cushion(g,{-1.72f,s*.665f,.775f},{1.38f,.075f,.16f},.03f,accent,1);
        cushion(g,{-2.40f,0,.765f},{.075f,1.26f,.15f},.03f,accent,1);
    }
    if (!detail) {
        for (float x:{-2.10f,-1.86f,-1.62f,-1.38f}) g.box({x,0,.8405f},{.010f,1.18f,.006f},accent);
        cushion(g.local({-1.30f,.32f,.92f},.1f,.55f),{},{.30f,.42f,.11f},.05f,accent,2);
        cushion(g.local({-1.30f,-.32f,.92f},-.06f,.55f),{},{.30f,.42f,.11f},.05f,Hide,2);
    }

    // Two seats in front, with cane in their backs.
    for (float s:{-1.f,1.f}) {
        Geo seat=g.local({.33f,s*.45f,0});
        cushion(seat,{0,0,.50f},{.50f,.52f,.13f},.05f,Hide,detail<2 ? 1 : 0);
        seat.box({0,0,.30f},{.34f,.36f,.32f},Dark);
        Geo rest=seat.local({-.275f,0,.56f},0,-.16f);
        cushion(rest,{0,0,.18f},{.10f,.50f,.42f},.045f,Hide,detail<2 ? 1 : 0);
        if (detail>1) continue;
        for (float w:{-1.f,1.f}) cushion(rest.local({.045f,w*.235f,.20f},-w*.55f),{},{.17f,.07f,.34f},.034f,accent,1);
        if (detail) continue;
        rest.box({-.054f,0,.17f},{.012f,.30f,.25f},Plank);
        for (int i=0;i<6;++i) rest.box({-.062f,-.115f+.046f*float(i),.17f},{.006f,.012f,.22f},Maple);
        for (int i=0;i<5;++i) rest.box({-.064f,0,.08f+.045f*float(i)},{.006f,.25f,.012f},Maple);
    }
}

void dashboard(Watercraft& out,Geo half,Geo g,int detail) {
    const auto at=[](float y) {return 1.10f-.16f*y*y;};
    const int n=steps(detail,10,2);
    plate(half,Plank,n,2,[&](float u,float v) {const float y=.955f*u; return V3{lerp(Dash+.03f,at(y),v),y,deck(Dash,y)-.010f};},Up);
    plate(half,Board,n,3,[&](float u,float v) {const float y=.955f*u; return V3{at(y)-.02f*std::sin(Pi*v)+.05f*v,y,lerp(deck(Dash,y)-.010f,.70f,v)};},{-1,0,.1f});
    plate(half,Dark,n,1,[&](float u,float v) {const float y=.955f*u; return V3{at(y)+.05f+.2f*v,y,.70f};},{0,0,-1});
    const V3 hub{.86f,.45f,.90f};
    if (detail<2) g.tube(hub+V3{.02f,0,0},{1.14f,.45f,.84f},.022f,Chrome,detail ? 5 : 9);
    Mesh wheel;
    if (detail<2) helmWheel(Geo{wheel},{},0,.19f,Gelcoat,detail);
    else Geo{wheel}.box({-.03f,0,0},{.02f,.32f,.32f},Gelcoat);
    out.parts.push_back({Watercraft::Moves::Wheel,hub,std::move(wheel)});
    if (detail>1) return;
    for (float y:{.80f,.60f,.30f,.14f,-.06f,-.24f}) gauge(g,{at(y)-.012f,y,.865f},{-1,0,.12f},.052f,0x9fd0ff,detail);
    if (detail) return;
    for (int i=0;i<7;++i) {const float y=.34f-.095f*float(i); g.tube({at(y)-.005f,y,.765f},{at(y)-.035f,y,.768f},.013f,Chrome,8);}
    // Throttles beside the wheel, and the maker's plate.
    for (float s:{-1.f,1.f}) {
        g.tube({.98f,.215f+.028f*s,.80f},{.90f,.215f+.028f*s,.93f},.007f,Chrome,6);
        g.ellipsoid({.90f,.215f+.028f*s,.935f},{.018f,.016f,.018f},s<0 ? Mat{0xb3261f,.3f} : Dark,8,6);
    }
    g.text({at(-.55f)-.038f,-.55f,.86f},unit(V3{.176f,1,0}),Up,"AQUARAMA",.060f,Chrome); // Turned with the curve of the dash.
}

void fittings(Geo half,Geo g,int detail) {
    if (detail>1) return;
    const int sides=detail ? 6 : 14;
    const auto on=[](float x,float y,float up=0) {return V3{x,y,deck(x,y)+up};};
    // Grilles in the foredeck.
    const V3 vent=on(2.62f,.44f);
    half.cone(vent,vent+Up*.035f,.100f,.082f,Chrome,sides);
    if (!detail) for (int i=0;i<5;++i) half.box(vent+V3{-.052f+.026f*float(i),0,.0365f},{.010f,.12f-.012f*std::abs(float(i-2)),.006f},Dark);
    // Horn and light on the king plank.
    const V3 lamp=on(2.25f,0);
    g.cone(lamp,lamp+Up*.05f,.05f,.03f,Chrome,sides);
    g.ellipsoid(lamp+Up*.11f,{.095f,.065f,.065f},Chrome,sides,detail ? 4 : 8);
    g.tube(lamp+V3{.075f,0,.11f},lamp+V3{.098f,0,.11f},.045f,lit(0xfff2d8,2.2f),sides);
    if (!detail) cleat(g,on(3.45f,0,.008f),0,.26f,detail);
    for (float x:{1.95f,3.05f}) half.ellipsoid(on(x,beam(x)-.10f,.012f),{.030f,.030f,.024f},Gelcoat,detail ? 5 : 8,4);
    // The searchlight on the end of the screen.
    const V3 post=on(.62f,1.13f);
    g.tube(post,post+Up*.17f,.010f,Chrome,6);
    g.ellipsoid(post+Up*.22f,{.075f,.062f,.062f},Chrome,sides,detail ? 4 : 8);
    g.tube(post+V3{.055f,0,.22f},post+V3{.078f,0,.22f},.046f,lit(0xfff2d8,2.f),sides);
    // Gills over the engines: chrome lips on a spear, each with a dark mouth behind it.
    const auto side=[](float x,float up) {
        float a=0,b=1;
        for (int i=0;i<22;++i) {const float m=.5f*(a+b); (flank(m,.8f).x<x ? a : b)=m;}
        const float u=.5f*(a+b);
        return flank(u,clamp(.80f+up/(rail(x)-chine(u).z),0,1));
    };
    bar(half,[&](float t) {return side(lerp(-2.85f,.15f,t),0)+V3{0,.004f,0};},steps(detail,14),.006f,.006f,Chrome,detail ? 3 : 5);
    for (int i=0;i<4;++i) {
        const V3 p=side(-2.32f+.27f*float(i),0);
        half.ellipsoid(p,{.085f,.040f,.034f},Chrome,detail ? 6 : 10,detail ? 3 : 4);
        half.ellipsoid(p+V3{-.052f,.016f,0},{.055f,.026f,.022f},Dark,detail ? 5 : 8,3);
    }
    for (float s:{-1.f,1.f}) {
        V3 p=side(3.12f,-.03f);
        p.y*=s;
        g.ellipsoid(p,{.085f,.028f,.030f},Chrome,detail ? 6 : 10,detail ? 3 : 6);
        g.ellipsoid(p+V3{.020f,s*.014f,0},{.045f,.022f,.020f},lit(s<0 ? 0xff3424 : 0x3cf08c,3.5f),8,4);
    }
    // Aft deck: steps with handrails over the transom, fillers, cleats and the ensign.
    if (!detail) for (float s:{-1.f,1.f}) cleat(g,on(-3.55f,s*.80f,.004f),.15f*s,.20f,detail);
    half.tube(on(-2.72f,.80f),on(-2.72f,.80f,.018f),.045f,Chrome,sides);
    if (!detail) plate(g,Gelcoat,8,2,[&](float u,float v) {const float x=lerp(-2.62f,-3.70f,u),y=lerp(-.20f,.20f,v); return on(x,y,.020f);},Up);
    for (float s:{-1.f,1.f}) pipe(g,{on(-3.05f,s*.25f,.01f),on(-3.12f,s*.25f,.05f),on(-3.7f,s*.25f,.05f),{-3.93f,s*.25f,.655f},{-4.02f,s*.25f,.585f},{-4.02f,s*.25f,.54f}},.012f,Chrome,detail ? 4 : 7,detail ? 1 : 4);
    half.tube({-4.10f,.70f,.10f},{-4.30f,.70f,.09f},.062f,Chrome,sides);
    half.tube({-4.10f,.70f,.10f},{-4.309f,.70f,.09f},.050f,Dark,sides);
    const V3 staff=on(-3.80f,0);
    g.tube(staff,staff+V3{-.20f,0,.62f},.010f,Plank,6);
    g.ellipsoid(staff+V3{-.202f,0,.635f},{.020f,.020f,.024f},lit(0xfff2d8,2.6f),8,5);
    constexpr std::array<RGB,3> ensign{0x1f8a4c,0xf0efe8,0xc8202c};
    for (int k=0;k<3;++k) cloth(g,{ensign[std::size_t(k)],.8f},detail ? 1 : 4,1,[&](float u,float v) {
        const float s=(float(k)+u)/3;
        return staff+V3{-.19f-.30f*s,.035f*std::sin(6*s)*s,.60f-.20f*v-.12f*s*s};
    },{0,1,0},.003f);
    if (detail) return;
    for (float s:{-1.f,1.f}) {
        lettering(g,"RIVA",1.70f,.13f,Chrome,s,[&](float x,float up) {return side(x,up-.05f);});
        lettering(g,"AQUARAMA",-.30f,.055f,Chrome,s,[&](float x,float up) {return side(x,up+.055f);});
    }
    const auto board=[](float y,float up) {
        const V3 p=flank(0,.66f+up/.68f);
        const float w=y/p.y;
        return V3{p.x-.03f*(1-w*w)-.012f,y,p.z+.05f*(1-w*w)*smooth(.6f,1,.66f)};
    };
    constexpr std::string_view name="AQUA DI SABLE";
    for (std::size_t i=0;i<name.size();++i) {
        const float y=(float(i)-6)*.066f;
        const V3 up=unit(board(y,.03f)-board(y,-.03f));
        g.text(board(y,0),{0,1,0},up,name.substr(i,1),.11f,Mat{0xf0ead8,.3f});
    }
    for (float s:{-1.f,1.f}) lettering(g,"PS 1962 A",2.42f,.070f,Chrome,s,[&](float x,float up) {return side(x,up-.045f);},.010f,.66f);
    // Two lifting rails along the bottom, and the bronze through which she cools her engines.
    const auto bottom=[](float u,float v) {return lerp(keel(u),chine(u),v);};
    for (float v:{.36f,.70f}) bar(half,[&](float t) {return bottom(lerp(.004f,.80f,t),v)-Up*.003f;},22,.017f,.004f,Gelcoat,4);
    for (float x:{-1.15f,-.85f}) {const float z=keel(.35f).z*.60f; half.tube({x,.44f,z},{x,.44f,z-.10f},.045f,Bronze,12); half.tube({x,.44f,z-.10f},{x,.44f,z-.106f},.030f,Dark,10);}
    // Wipers at rest on the glass, a mirror on the frame, chrome along the dash.
    for (float s:{-1.f,1.f}) {
        const auto pane=[&](float t,float v) {V3 p=lerp(foot(t),brow(t),v)+V3{.016f,0,.012f}; p.y*=s; return p;};
        g.beam(pane(.13f,.02f),pane(.24f,.30f),.010f,.008f,Chrome);
        g.beam(pane(.17f,.10f),pane(.33f,.52f),.012f,.010f,Dark);
    }
    g.tube(brow(0)-Up*.01f,brow(0)-V3{.05f,0,.075f},.007f,Chrome,6);
    g.ellipsoid(brow(0)-V3{.055f,0,.095f},{.022f,.115f,.036f},Chrome,14,6);
    g.quad(brow(0)-V3{.080f,-.090f,.075f},brow(0)-V3{.080f,.090f,.075f},brow(0)-V3{.080f,.090f,.115f},brow(0)-V3{.080f,-.090f,.115f},glass(0x8ea6b5,.85f));
    const auto dash=[](float y,float z) {return V3{1.10f-.16f*y*y-.004f+.05f*sat((.97f-z)/.27f),y,z};};
    bar(g,[&](float t) {return dash(lerp(-.93f,.93f,t),.712f);},14,.007f,.009f,Chrome,5);
    // Below it a duckboard between the seats, courtesy lights and the extinguisher.
    for (int i=0;i<5;++i) g.box({.45f,-.096f+.048f*float(i),Floor+.010f},{1.10f,.036f,.018f},Plank);
    for (float x:{.05f,.75f}) half.tube({x,opening(x)+.01f,.34f},{x,opening(x)-.014f,.34f},.022f,lit(0xffd9a0,1.6f),10);
    g.tube({.98f,-.82f,Floor+.03f},{.98f,-.82f,Floor+.30f},.042f,Mat{0xb3261f,.3f},12);
    g.cone({.98f,-.82f,Floor+.30f},{.98f,-.82f,Floor+.35f},.040f,.014f,Chrome,10);
    // Bow line, laid down in a flat coil.
    bar(g,[&](float t) {return on(3.86f,0,.016f)+V3{dir(3*Tau*t)*lerp(.14f,.05f,t),0};},42,.011f,.011f,Mat{0xe6e0cf,.9f},5);
}

void below(Watercraft& out,Geo half,int detail) {
    using enum Watercraft::Moves;
    const V3 shaft{-3.20f,.48f,-.50f},post{-3.66f,.48f,-.20f};
    half.tube({-1.7f,.44f,-.24f},shaft-V3{.08f,0,0},.020f,Brushed,detail ? 4 : 8);
    if (detail<2) for (float s:{-1.f,1.f}) blade(half,{{{-3.00f,.48f+.12f*s,-.17f},.12f,.022f,{0,1,0}},{{-3.05f,.48f+.01f*s,-.49f},.10f,.018f,{0,1,0}}},Bronze,1);
    partners(out,Screw,shaft,[&](Geo g) {screw(g,.19f,3,Bronze,detail);});
    partners(out,Rudder,post,[&](Geo g) {
        g.tube({0,0,.06f},{0,0,-.08f},.020f,Bronze,detail ? 4 : 8);
        blade(g,{{{.09f,0,-.05f},.30f,.034f,{0,1,0}},{{.06f,0,-.50f},.22f,.022f,{0,1,0}}},Bronze,detail);
    });
}

} // namespace

void riva(Watercraft& out,Mat paint,int detail) {
    // The wood stays wood. In her own colours the stripe and the leather are turquoise.
    const Mat trim=paint.color==boatColor(Vessel::Riva,0) ? lacquer(0x1c9a9e) : paint;
    Geo g{out.body};
    bothSides(g,[&](Geo half) {
        hullShell(half,trim,detail);
        decks(half,detail);
        screen(half,detail);
    });
    Mesh inside;
    Geo half{inside};
    lounge(half,g,trim,detail);
    dashboard(out,half,g,detail);
    fittings(half,g,detail);
    below(out,half,detail);
    mirrorBody(g,inside);
    helmsman(out,{.34f,.45f,.565f},detail);
}

} // namespace night

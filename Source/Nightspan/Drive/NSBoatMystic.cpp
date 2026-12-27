#include "NSBoatyard.h"

namespace night {
namespace {
using namespace yard;

constexpr Mat Graphite{0x1f2328,.22f,.38f,0,Surface::Paint}, White{0xe8eae8,.20f,.02f,0,Surface::Paint}, Hide{0x24262a,.55f},
              Titanium=steel(0xa79c90,.30f), Scorched=steel(0x6b5a6e,.34f), Hot=lit(0xff4a14,1.8f);
constexpr float Tail=-6.75f, Tip=7.90f, Joint=5.75f, Inner=.80f;

float along(float u) {return 1-std::pow(1-u,1.30f);}
float beam(float x) {return section(x,{{Tail,1.60f},{-3,1.74f},{1,1.73f},{4,1.55f},{6.4f,1.28f},{7.5f,1.09f},{Tip,1.0f}});}
float rail(float x) {return section(x,{{Tail,.90f},{0,1.00f},{4,.97f},{6.6f,.83f},{Tip,.64f}});}
float inside(float x) {return section(x,{{Tail,Inner},{Joint,Inner},{6.7f,.89f},{Tip,.998f}});}
float roof(float x) {return section(x,{{Tail,.28f},{0,.34f},{4,.46f},{Joint,.58f}});} // Of the tunnel.
V3 keel(float x) {return {x,section(x,{{Tail,.87f},{4,.89f},{6.8f,.96f},{Tip,1.0f}}),section(x,{{Tail,-.40f},{0,-.44f},{3.6f,-.32f},{6,.0f},{7.2f,.34f},{Tip,.62f}})};}
V3 chine(float x) {return {x,section(x,{{Tail,1.47f},{2,1.49f},{5,1.27f},{7,1.06f},{Tip,1.0f}}),section(x,{{Tail,.0f},{0,.03f},{4,.17f},{6.4f,.40f},{Tip,.63f}})};}
V3 flank(float x,float v) {
    V3 p=lerp(chine(x),V3{x,beam(x),rail(x)},v);
    p.y+=4*v*(1-v)*section(x,{{Tail,.05f},{3,.04f},{6,-.01f},{Tip,0}});
    return p;
}
// One wing from rail to rail with a spine down the middle that carries the engines.
float deck(float x,float y) {
    const float a=std::abs(y),w=sat(a/beam(x));
    const float spine=section(x,{{Tail,.10f},{-5,.24f},{-3.6f,.25f},{-1,.17f},{2,.09f},{Joint,0}});
    return rail(x)+(1-w*w)*section(x,{{Tail,.05f},{1,.10f},{Joint,.05f},{Tip,0}})+spine*smooth(.98f,.42f,a);
}
float lead(float w) {return Joint-.75f*(1-w*w);} // Front edge of the deck between the hulls.

void hulls(Geo g,Mat paint,int detail) {
    const int n=steps(detail,40);
    const auto x=[](float u) {return lerp(Tail,Tip,along(u));};
    plate(g,Graphite,n,steps(detail,4),[&](float u,float v) {return lerp(keel(x(u)),chine(x(u)),v);},{0,.4f,-1});
    // A shard of colour rises along the side: dark, white edge, then paint.
    const auto low=[](float u) {return .22f+.40f*smooth(.15f,.95f,u)+.10f*smooth(.28f,.31f,u);};
    const auto part=[&](Mat m,int across,const auto& a,const auto& b) {
        plate(g,m,n,across,[&](float u,float v) {return flank(x(u),lerp(a(u),b(u),v));},{0,1,0});
    };
    part(Graphite,steps(detail,4),[](float) {return 0.f;},low);
    part(White,1,low,[&](float u) {return low(u)+.07f;});
    part(paint,steps(detail,5),[&](float u) {return low(u)+.07f;},[](float) {return 1.f;});
    // Inner wall: straight, up to the tunnel, and ahead of the wing up to the rail of the sponson.
    const auto top=[](float s) {return s<Joint ? roof(s) : lerp(roof(Joint),deck(s,inside(s)),smooth(Joint,Joint+.25f,s));};
    plate(g,Graphite,n,steps(detail,3),[&](float u,float v) {
        const float s=x(u);
        const V3 k=keel(s);
        return V3{s,lerp(k.y,inside(s),v),lerp(k.z,top(s),v)};
    },{0,-1,0});
    plate(g,Graphite,steps(detail,6,2),1,[&](float u,float v) { // Closes the corner where the wing meets the sponson.
        const float s=lerp(Joint-.03f,Joint+.35f,u),y=inside(s)-.003f;
        return V3{s,y,lerp(top(s)-.05f,deck(s,y),v)};
    },{0,-1,0});
    plate(g,Dark,n/2+1,steps(detail,8),[&](float u,float v) {
        const float s=lerp(Tail,lead(v),u);
        return V3{s,Inner*v,roof(std::min(s,Joint))+(1-v)*.02f};
    },{0,0,-1});
    // The wing's front edge is round and joins roof and deck.
    plate(g,paint,steps(detail,8,2),steps(detail,6,2),[&](float u,float v) {
        const float y=Inner*u,s=lead(u),a=roof(s)+(1-u)*.02f,b=deck(s,y),t=Pi*v;
        return V3{s+.16f*std::sin(t),y,lerp(a,b,.5f-.5f*std::cos(t))};
    },{1,0,0});
    // Transom of the sponson and of the wing between them.
    plate(g,Graphite,10,steps(detail,4),[](float u,float v) {
        const V3 k=keel(Tail),knee{Tail,Inner,roof(Tail)};
        const V3 in=u<.5f ? lerp(k,knee,2*u) : lerp(knee,V3{Tail,Inner,deck(Tail,Inner)},2*u-1);
        const V3 out=u<.2f ? lerp(k,chine(Tail),5*u) : flank(Tail,(u-.2f)/.8f);
        V3 p=lerp(in,out,v);
        if (u==1) p.z=deck(Tail,p.y);
        return p;
    },{-1,0,0});
    plate(g,Graphite,1,steps(detail,5),[](float u,float v) {const float y=Inner*v; return V3{Tail,y,lerp(roof(Tail)+(1-v)*.02f,deck(Tail,y),u)};},{-1,0,0});
    if (detail>1) return;
    bar(g,[&](float t) {return flank(x(t),1)+V3{0,.002f,-.014f};},n,.018f,.014f,Black,detail ? 4 : 6);
    bar(g,[&](float t) {return chine(x(lerp(0.f,.97f,t)))+V3{0,.006f,0};},n,.018f,.008f,Graphite,detail ? 3 : 5);
}

void decks(Geo g,Mat paint,int detail) {
    // Colours by distance from the middle: a white arrow on a dark spine, paint outside.
    struct Stripe {float to; Mat m;};
    const std::array<Stripe,4> bands{{{.20f,White},{.24f,Graphite},{.62f,paint},{Inner,Graphite}}};
    const int n=steps(detail,30);
    float from=0;
    for (const Stripe& s:bands) {
        const float a=from;
        from=s.to;
        if (detail>1 && s.to==.24f) {from=.20f; continue;}
        plate(g,s.m,n,steps(detail,4,1),[&](float u,float v) {
            const float y=lerp(a,s.to,v),x=lerp(Tail,lead(y/Inner),u);
            return V3{x,y,deck(x,y)};
        },Up);
    }
    const auto outer=[&](Mat m,float a,float b,float c0,float c1,int k,int across) {
        plate(g,m,k,across,[&](float u,float v) {
            const float x=lerp(a,b,u),w=lerp(c0,c1,v),y=lerp(inside(x),beam(x),w);
            return V3{x,y,deck(x,y)};
        },Up);
    };
    for (int fore=0;fore<2;++fore) {
        const float a=fore ? Joint : Tail,b=fore ? Tip : Joint;
        const int k=fore ? steps(detail,10,2) : n;
        outer(paint,a,b,0,.62f,k,steps(detail,4));
        outer(White,a,b,.62f,.72f,k,1);
        outer(Graphite,a,b,.72f,1,k,steps(detail,2));
    }
}

// A closed cell for each of the two men, side by side, like the canopy of a fighter.
V3 dome(float u,float a) { // From tail to nose and over from the outer sill to the inner.
    const float x=lerp(-4.35f,-.62f,u);
    const float w=section(x,{{-4.35f,.03f},{-3.7f,.27f},{-2.7f,.385f},{-1.8f,.36f},{-1.1f,.22f},{-.62f,.02f}});
    const float h=section(x,{{-4.35f,.0f},{-3.75f,.40f},{-3.05f,.645f},{-2.55f,.69f},{-1.9f,.52f},{-1.2f,.22f},{-.62f,.0f}});
    const float y=.52f-w*std::cos(a);
    return {x,y,deck(x,y)-.012f+h*std::pow(std::max(0.f,std::sin(a)),.80f)};
}

void canopies(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    const int round=steps(detail,14,3);
    const auto strip=[&](Mat m,float a,float b,int n,float low=0,float up=0) {
        plate(half,m,n,round,[&](float u,float v) {return dome(lerp(a,b,u),lerp(low,Pi-low,v))+Up*up;},Up);
    };
    Mat pane=clear(120);
    if (detail>1) pane=glass(0x14202a,.5f);
    strip(paint,0,.24f,steps(detail,5,2));
    strip(Graphite,.24f,.27f,1);
    strip(pane,.27f,.90f,steps(detail,16));
    strip(Graphite,.90f,1,steps(detail,3));
    // Bulkheads behind and ahead of the cell.
    if (detail<2) for (float e:{0.f,1.f}) plate(half,Hide,1,round,[&](float u,float v) {
        const float at=e ? .905f : .262f;
        const V3 p=dome(at,Pi*v)-Up*.006f,mid=lerp(dome(at,0),dome(at,Pi),.5f);
        return lerp(mid,p,u);
    },{1-2*e,0,0});
    if (detail<2) {
        // Sill, the hoop over the pilot's head and the dark cell below the glass.
        for (float s:{0.f,Pi}) bar(half,[&](float t) {return dome(lerp(.02f,.98f,t),s)+Up*.014f;},steps(detail,16,3),.016f,.016f,Graphite,detail ? 4 : 6);
        for (float s:{-1.f,1.f}) plate(half,Graphite,1,round,[&](float u,float v) {return dome(.475f+.012f*u,Pi*v)+Up*(s>0 ? .008f : -.006f);},Up*s);
        plate(half,Dark,steps(detail,12,3),steps(detail,6,2),[](float u,float v) {
            const V3 a=dome(lerp(.20f,.93f,u),0),b=dome(lerp(.20f,.93f,u),Pi);
            const float y=lerp(a.y,b.y,v);
            return V3{a.x,y,deck(a.x,y)+.018f};
        },Up);
        plotter(g.local({-1.92f,.52f,1.34f},Pi,.30f),{.24f,.13f},2,detail);
        plotter(g.local({-1.92f,-.52f,1.34f},Pi,.30f),{.24f,.13f},1,detail);
        for (float y:{-.52f,.52f}) cushion(g,{-1.80f,y,1.28f},{.22f,.42f,.17f},.04f,Carbon,detail ? 0 : 1);
    }
    for (float y:{-.52f,.52f}) {
        if (detail<2) bucket(g.local({-2.62f,y,.79f}),Carbon,Hide,Mat{paint.color,.5f},1);
    }
    helmsman(out,{-2.62f,.52f,.79f},0x1c2025,paint.color,std::max(detail,1));
    if (detail<2) racer(g.local({-2.62f,-.52f,.79f}),0x1c2025,0xe6e8e6,1);
}

void machinery(Watercraft& out,Geo half,Geo g,Mat paint,int detail) {
    using enum Watercraft::Moves;
    const int sides=detail==0 ? 18 : detail==1 ? 9 : 5;
    // Two turbines under humps with their mouths behind the canopies, their pipes over the transom.
    const auto hump=[](float u,float t,float share=1) {
        const float x=lerp(-6.15f,-4.50f,u),r=share*lerp(.205f,.265f,smooth(0,.5f,u));
        const float y=.42f-r*std::cos(t);
        return V3{x,y,deck(x,.42f)-.03f+1.12f*r*std::sin(t)};
    };
    plate(half,Graphite,steps(detail,8,2),steps(detail,10,3),[&](float u,float v) {return hump(u,Pi*v);},Up);
    for (float end:{0.f,1.f}) plate(half,Dark,1,steps(detail,10,3),[&](float u,float v) {return hump(end,Pi*v,.01f+.99f*u)-V3{(end-.5f)*.03f,0,0};},{2*end-1,0,0});
    const V3 a{-5.95f,.42f,1.20f},b{-7.12f,.42f,1.32f};
    half.cone(a,b,.17f,.195f,Titanium,sides,detail>1);
    if (detail>1) half.tube(lerp(a,b,.98f),b+(b-a)*.035f,.15f,Carbon,sides);
    else plate(half,Scorched,sides,2,[&](float u,float v) { // Inside, seen from behind.
        const V2 d=dir(Tau*u);
        return lerp(a,b,lerp(.25f,1.f,v))+V3{0,d.x,d.y}*lerp(.150f,.183f,v);
    },{0,1,0});
    if (detail<2) half.tube(lerp(a,b,.20f),lerp(a,b,.27f),.155f,Hot,sides);
    if (detail<2) {
        half.torus(b,b-a,.189f,.012f,Scorched,sides,detail ? 3 : 6);
        half.torus(lerp(a,b,.45f),b-a,.184f,.014f,Brushed,sides,detail ? 3 : 6);
        bar(half,[&](float t) {return hump(1,Pi*t);},steps(detail,12),.014f,.014f,White,detail ? 4 : 6);
        for (int i=0;i<(detail ? 3 : 6);++i) plate(half,Dark,1,4,[&](float u,float v) {
            const float x=-6.434f+.07f*float(i)*(detail ? 2.f : 1.f)+.028f*u,y=lerp(.95f,1.29f,v);
            return V3{x,y,deck(x,y)+.010f};
        },Up);
    }
    // Two fins and the wing on top of them.
    blade(half,{{{-5.72f,1.36f,.86f},1.05f,.075f,{0,1,0}},{{-6.10f,1.34f,1.45f},.86f,.060f,{0,1,0}},{{-6.32f,1.32f,1.86f},.80f,.050f,{0,1,0}}},paint,detail,2);
    blade(g,{{{-6.24f,-1.66f,1.855f},.84f,.075f,Up},{{-6.24f,1.66f,1.855f},.84f,.075f,Up}},paint,detail,2);
    if (detail<2) for (float s:{-1.f,1.f}) cushion(g,{-6.66f,s*1.67f,1.83f},{.96f,.030f,.24f},.012f,Graphite,detail ? 0 : 1);
    g.box({-7.080f,0,1.855f},{.030f,1.50f,.024f},lit(0xff3424,2.6f));
    if (detail<2) g.text({-6.62f,0,1.903f},{0,1,0},{1,0,0},"PORT SABLE",.42f,ink(paint));
    if (!detail) {
        for (float s:{-1.f,1.f}) {
            lettering(g,"77",3.4f,.40f,ink(paint),s,[&](float x,float up) {return flank(x,.80f+up/.80f);},.012f);
            lettering(g,"SABLE STORM",-2.2f,.27f,ink(paint),s,[&](float x,float up) {return flank(x,.76f+up/.96f);},.012f);
            V3 p=flank(6.7f,.86f);
            p.y=s*(p.y+.012f);
            sideLight(g,p,.24f*s,s<0 ? 0xff3424 : 0x3cf08c,detail);
            cleat(g,{6.3f,s*1.08f,deck(6.3f,1.08f)+.003f},-.15f*s,.18f,detail);
            cleat(g,{-6.5f,s*1.44f,deck(-6.5f,1.44f)+.003f},0,.18f,detail);
        }
        const V3 mark{2.9f,0,deck(2.9f,0)+.016f};
        g.text(mark,{0,1,0},{1,0,0},"77",.34f,Graphite);
        // Her name across the stern, drains and tow eyes beside the drives.
        g.text({Tail-.014f,0,.74f},{0,1,0},Up,"MYSTIC",.25f,White,.72f);
        g.text({Tail-.014f,0,.49f},{0,1,0},Up,"PS 7707 R",.11f,White,.66f);
        half.torus({Tail-.028f,1.42f,.66f},{0,1,0},.032f,.010f,Chrome,12,6);
        for (float z:{.20f,.30f}) {
            half.tube({Tail+.01f,1.44f,z},{Tail-.020f,1.44f,z},.026f,Brushed,10);
            half.tube({Tail-.020f,1.44f,z},{Tail-.029f,1.44f,z},.015f,Dark,8);
        }
        // Running rails and the two dark vents behind which the bottom lifts.
        const auto floor=[](float x,float v) {return lerp(keel(x),chine(x),v);};
        for (float v:{.34f,.68f}) bar(half,[&](float t) {return floor(lerp(Tail+.04f,6.6f,t),v)-Up*.006f;},24,.030f,.006f,Graphite,4);
        for (float x:{-3.7f,-1.1f}) {
            plate(half,Dark,5,1,[&](float u,float v) {return floor(x+.075f*v-.16f*u,u)-Up*.009f;},{0,.3f,-1});
            plate(half,Dark,3,1,[&](float u,float v) {return flank(x-.16f-.10f*u+(.075f+.09f*u)*v,.20f*u)+V3{0,.010f,0};},{0,1,0});
        }
        // Way out through the tunnel, one below each seat.
        cushion(half,{-2.75f,.44f,roof(-2.75f)+.002f},{.74f,.52f,.034f},.012f,Mat{0xe4581c,.4f},1);
        half.tube({-2.95f,.44f,roof(-2.75f)-.030f},{-2.55f,.44f,roof(-2.75f)-.030f},.013f,Brushed,6);
        for (float x:{-2.95f,-2.55f}) half.tube({x,.44f,roof(-2.75f)-.030f},{x,.44f,roof(-2.75f)},.011f,Brushed,6);
        // Canopies: bolts round the frame, the handle and what the rescue divers look for.
        for (int i=0;i<9;++i) {
            const V3 p=dome(.255f,lerp(.35f,Pi-.35f,float(i)/8)),way=unit(p-lerp(dome(.255f,0),dome(.255f,Pi),.5f));
            half.tube(p-way*.004f,p+way*.007f,.013f,Brushed,6);
        }
        pipe(half,{dome(.945f,Pi-.60f),dome(.945f,Pi-.60f)+V3{-.02f,.035f,.02f},dome(.915f,Pi-.60f)+V3{0,.035f,.02f},dome(.915f,Pi-.60f)},.009f,Brushed,6,3);
        for (float s:{-1.f,1.f}) {
            lettering(g,"RESCUE",-3.68f,.085f,ink(paint),s,[](float x,float up) {return dome((x+4.35f)/3.73f,Pi-.62f-up*2.3f);},.012f,.66f);
            lettering(g,"VESPER",1.6f,.19f,White,s,[](float x,float up) {return flank(x,.24f+up/.86f);},.012f,.80f);
        }
        // Pitot between the prongs, seams and caps on the hatch over the tanks.
        g.cone({lead(0)+.10f,0,.80f},{lead(0)+.62f,0,.80f},.016f,.006f,Brushed,8);
        for (float s:{.46f,.94f}) bar(half,[&](float t) {const float x=lerp(.32f,1.25f,t); return V3{x,s,deck(x,s)+.002f};},6,.006f,.006f,Dark,4);
        for (float x:{.32f,1.25f}) bar(half,[&](float t) {const float y=lerp(.46f,.94f,t); return V3{x,y,deck(x,y)+.002f};},4,.006f,.006f,Dark,4);
        half.tube({3.6f,1.14f,deck(3.6f,1.14f)-.004f},{3.6f,1.14f,deck(3.6f,1.14f)+.012f},.050f,Brushed,14);
        half.tube({3.6f,1.14f,deck(3.6f,1.14f)+.012f},{3.6f,1.14f,deck(3.6f,1.14f)+.020f},.026f,Dark,10);
        // Panels fastened with quarter turns.
        for (float x:{1.6f,-.35f}) bar(g,[&](float t) {const float y=lerp(-1.2f,1.2f,t); return V3{x,y,deck(x,y)+.002f};},16,.006f,.006f,Dark,4);
        for (float x:{.5f,1.05f}) for (float s:{-1.f,1.f}) half.tube({x,.7f+.25f*s,deck(x,.7f+.25f*s)},{x,.7f+.25f*s,deck(x,.7f+.25f*s)+.010f},.020f,Brushed,6);
    }
    // Stern drives.
    const V3 yoke{-6.86f,1.12f,.12f};
    partners(out,Outboard,yoke,[&](Geo at) {
        cushion(at,{.03f,0,.03f},{.20f,.34f,.40f},.05f,Black,detail ? 0 : 1);
        blade(at,{{{.04f,0,.14f},.42f,.17f,{0,1,0}},{{0,0,-.22f},.32f,.12f,{0,1,0}},{{.02f,0,-.58f},.32f,.09f,{0,1,0}}},Graphite,detail,2);
        if (detail<2) sweep(at,{{{.14f,0,-.57f},.012f,.012f},{{.03f,0,-.57f},.062f,.062f},{{-.22f,0,-.57f},.070f,.070f},{{-.31f,0,-.57f},.054f,.054f}},Brushed,detail==0 ? 12 : 5,detail ? 1 : 3);
        blade(at,{{{-.02f,0,-.58f},.26f,.030f,{0,1,0}},{{-.12f,0,-.81f},.13f,.014f,{0,1,0}}},Brushed,detail);
        if (!detail) for (float s:{-1.f,1.f}) at.tube({.08f,s*.15f,-.04f},{-.24f,s*.08f,-.14f},.017f,Chrome,7);
    });
    partners(out,Screw,{-7.20f,1.12f,-.45f},[&](Geo at) {screw(at,.21f,detail>1 ? 4 : 6,steel(0xd2c8b4,.18f),detail);},yoke,true);
}

} // namespace

void mystic(Watercraft& out,Mat paint,int detail) {
    Geo g{out.body};
    Mesh mesh;
    Geo half{mesh};
    hulls(half,paint,detail);
    decks(half,paint,detail);
    canopies(out,half,g,paint,detail);
    machinery(out,half,g,paint,detail);
    mirrorBody(g,mesh);
}

} // namespace night

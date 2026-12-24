#include "NSMesh.h"

namespace night {
namespace {

// These two service lanes are on the flat quay shelf. Leave the road builders
// the full width of the walk and its sloping back, including at the crossing.
constexpr float freightBed=Shelf+.005f, freightInk=Shelf+.011f;
constexpr Mat binWhite{0xdedaca,.55f,0,.045f,Surface::Marking};

// Use the worn center of the street stripe texture, running along the stroke.
void freightStroke(Geo g,V3 a,V3 b,V3 c,V3 d,Mat ink,float phase=0) {
    const float v=phase+len(b-a)/3.2f;
    g.panel(a,b,c,d,ink,{.336f,phase},{.336f,v},{.738f,v},{.738f,phase});
}

} // namespace

void freightGeometry(Tile& out,const City&,const Cell& cell,int detail) {
    if (out.mesh.layout) return;
    const bool kiln=cell.y==cellCoord(Jumps[1].toe.y);
    if (kiln) {
        if (cell.x<cellCoord(1512) || cell.x>cellCoord(2388)) return;
    } else if (cell.y<cellCoord(-1413) || cell.y>cellCoord(Jumps[2].toe.y) ||
               cell.x<cellCoord(907) || cell.x>cellCoord(2333)) return;

    const Jump& jump=Jumps[kiln ? 1 : 2];
    const V2 west=jump.direction,across=right(west),toe=jump.toe.xy();
    const V2 entry=kiln ? V2{2387.65f,1304} : V2{2332.65f,toe.y};
    const V2 landing{kiln ? 1972.65f : 1487.65f,toe.y};
    const V2 exit=kiln ? V2{1512.35f,toe.y} : V2{907.35f,-1409.53f};
    const float half=.5f*jump.width,edge=half-.26f;
    const Mat bed{kiln ? 0x94877bu : 0x858e98u,.52f,0,0,Surface::Asphalt};
    const Mat stripe=kiln ? Mat{0xe7a446,.51f,0,.055f,Surface::Marking} : binWhite;
    const Mat signal=kiln ? binWhite : Mat{0x6ec3c6,.49f,0,.055f,Surface::Marking};
    Geo g{out.mesh};
    auto owns=[&](V2 p){return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;};

    // One owner per short panel. All distances and texture phases continue
    // through tile boundaries, even when neighboring tiles use different LODs.
    float station=0;
    auto panel=[&](V2 a,V2 b,V2 u,V2 v) {
        const float run=len(b-a),start=station;
        station+=run;
        if (!owns((a+b)*.5f)) return;
        auto point=[&](float t,float y,float z){return V3{lerp(a+u*y,b+v*y,t),z};};
        auto pave=[&](float lo,float hi,float z,Mat mat) {
            g.quad(point(0,lo,z),point(1,lo,z),point(1,hi,z),point(0,hi,z),mat,
                   {run/5,(hi-lo)/5},{std::fmod(start/5,1.f),lo/5});
        };
        pave(-half,half,freightBed,bed);
        for (float side:{-1.f,1.f}) {
            const float y=side*edge;
            Rng wear{mixBits(unsigned(start*10)+(side>0 ? 17u : 59u))};
            Mat ink=stripe;
            ink.color=tint(stripe.color,wear.range(.81f,1.f));
            const float end=run>10 && wear.value()<.35f ? 1-wear.range(.12f,.68f)/run : 1.f;
            freightStroke(g,point(0,y-.09f,freightInk),point(end,y-.09f,freightInk),
                          point(end,y+.09f,freightInk),point(0,y+.09f,freightInk),
                          ink,std::fmod(start/3.2f+y,1.f));
            if (detail) continue;
            const float wheel=side*.88f;
            pave(wheel-.17f,wheel+.17f,Shelf+.008f,{tint(bed.color,.84f),.43f,0,0,Surface::Asphalt});
            if (run<10 || (b.x<toe.x+70 && a.x>landing.x-75)) continue;
            // Cart alignment ticks, paired like sleepers at the rail depot.
            auto tick=[&](float t) {
                const float inner=side*(edge-.57f),outer=side*(edge-.12f);
                const float s=t-side*.14f/run;
                freightStroke(g,point(t,inner,freightInk),point(t,outer,freightInk),
                              point(s,outer,freightInk),point(s,inner,freightInk),ink);
            };
            tick(.45f);
            if (!kiln) tick(.45f+.48f/run);
        }
    };
    auto straight=[&](V2 a,V2 b) {
        const int n=int(std::ceil(len(b-a)/19.f));
        for (int i=0;i<n;++i)
            panel(lerp(a,b,float(i)/n),lerp(a,b,float(i+1)/n),across,across);
    };

    if (kiln) {
        // Opposing tangent arcs from Ballast Loop, meeting at (2295,1335).
        constexpr float radius=(55.f*55+31*31)/62;
        const float angle=std::atan2(55.f,radius-31);
        const V2 begin{2350,1304},end{2240,toe.y};
        straight(entry,begin);
        V2 last=begin,axis=across;
        for (int i=1;i<=32;++i) {
            const V2 d=dir(angle*std::min(i,32-i)/16);
            const V2 offset{-radius*d.y,radius*(1-d.x)};
            const V2 p=i<=16 ? begin+offset : end-offset;
            const V2 next{-d.y,-d.x};
            panel(last,p,axis,next);
            last=p;
            axis=next;
        }
        straight(end,toe);
        straight(landing,exit);
    } else {
        straight(entry,toe);
        // Ease onto the 1:5 diagonal to Station Road. Keep the final cut
        // parallel to the sidewalk, so the high corner never rides the walk.
        V2 last{1200,toe.y};
        straight(landing,last);
        for (int i=1;i<=8;++i) {
            const V2 p{1200.f-10*i,toe.y-.125f*i*i};
            panel(last,p,across,across);
            last=p;
        }
        straight(last,exit);
    }
    if (detail==2) return;

    // Local X follows the load. All of these stencils sit on the straights.
    auto mark=[&](V2 p,V2 forward=V2{-1,0}) {
        return g.local(Frame{{p,freightInk},{forward,0},{right(forward),0},Up});
    };
    auto bar=[](Geo paint,float x,float y,float length,float width,Mat ink,float skew=0) {
        const V3 a{x-length*.5f,y-width*.5f,0},b=a+V3{length,skew,0};
        const V3 acrossBar{0,width,0};
        freightStroke(paint,a,b,b+acrossBar,a+acrossBar,ink);
    };
    auto word=[&](V2 p,std::string_view text,V2 forward=V2{-1,0}) {
        if (owns(p)) mark(p,forward).text({},{0,1,0},{1,0,0},text,2.65f,binWhite,.19f);
    };
    auto arrow=[&](V2 p) {
        if (!owns(p)) return;
        Geo paint=mark(p);
        bar(paint,-1.35f,0,3.3f,.27f,stripe);
        freightStroke(paint,{.3f,-1.16f,0},{2.6f,-.06f,0},{2.6f,.06f,0},{.3f,1.16f,0},stripe);
    };

    word(entry+west*7,kiln ? "KILN" : "DEPOT");
    arrow(entry+west*16);
    if (!kiln) for (float x:{2160.f,1990.f,1820.f}) arrow({x,toe.y});
    arrow(toe-west*130);
    word(toe-west*82,kiln ? "BINS" : "RAIL");
    // Tighter pairs on approach, long parallel touchdown bars on the far
    // apron. Leave an open wheel path and keep all paint off the jump.
    for (float distance:{65.f,45.f,29.f,17.f,9.f,4.f}) {
        const V2 p=toe-west*distance;
        if (!owns(p)) continue;
        for (float side:{-1.f,1.f}) {
            bar(mark(p),0,side*1.96f,2.4f,.39f,signal,-side*.64f);
            if (!detail) bar(mark(p),-1.32f,side*1.96f,2.4f,.14f,signal,-side*.64f);
        }
    }
    for (V2 p:{toe-west*.98f,landing+west*1.1f}) {
        if (!owns(p)) continue;
        for (int i=-3;i<=3;++i)
            bar(mark(p),0,i*.61f,1.5f,.35f,i%2 ? stripe : signal);
    }
    for (float distance:{9.f,24.f,39.f,54.f,69.f}) {
        const V2 p=landing+west*distance;
        if (!owns(p)) continue;
        for (float side:{-1.f,1.f}) {
            bar(mark(p),0,side*1.68f,6.6f,.32f,signal);
            if (!detail) bar(mark(p),0,side*2.02f,6.6f,.09f,stripe);
        }
    }
    word(landing+west*91,kiln ? "FOUNDRY" : "STATION");
    arrow(landing+west*102);
    // Give fast arrivals an advance warning before the depot bend or the
    // last 250 m to Foundry Avenue, then repeat it at the street approach.
    word(landing+west*210,"SLOW");
    const V2 outbound=kiln ? west : unit(V2{-1,-.2f});
    word(exit-outbound*65,"SLOW",outbound);
    for (float distance:{145.f,98.f,60.f,32.f,14.f}) {
        const V2 p=exit-outbound*distance;
        if (!owns(p)) continue;
        for (float side:{-1.f,1.f})
            bar(mark(p,outbound),0,side*1.12f,.35f,1.12f,stripe);
    }
    if (!detail) {
        // Chipped cooperative square on the bin return, locker number
        // between the paired load lines on the station approach.
        const V2 p=toe-west*92;
        if (owns(p)) {
            Geo paint=mark(p);
            if (kiln) {
                for (float side:{-1.f,1.f}) bar(paint,0,side*.78f,2.8f,.16f,binWhite);
                bar(paint,1.32f,0,.16f,1.4f,binWhite);
                bar(paint,-1.32f,-.24f,.16f,.92f,binWhite);
                bar(paint,-1.32f,.55f,.16f,.3f,binWhite);
            } else {
                word(p,"814");
                for (float side:{-1.f,1.f}) bar(paint,0,side*1.14f,3.4f,.13f,signal);
            }
        }
    }
    const V2 hold=exit-outbound*4;
    if (owns(hold)) for (int i=-3;i<=3;++i)
        bar(mark(hold,outbound),0,i*.59f,.38f,.45f,binWhite);
}

} // namespace night

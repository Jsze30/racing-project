#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat girder{0x374654,.45f,.57f,0,Surface::Metal};
constexpr Mat shadow{0x18232c,.64f,.26f,0,Surface::Metal};
constexpr Mat zinc=steel(0x9eafb0,.42f);
constexpr Mat stop=lit(0xff482e,3.2f);
constexpr float flange=.24f;

bool owns(const Cell& cell,V2 p) {
    return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;
}

// Paint only the quay itself, never a street, a raised walk or a service deck.
bool openPaving(const City& city,V2 p) {
    const float ground=city.landHeight(p);
    if (ground<Shelf || ground>Shelf+.2f) return false;
    float deck;
    if (city.transferHeight({p,Shelf+.5f},deck)) return false;
    const Hit road=city.sample({p,6});
    return !road.valid() || std::abs(road.groundZ-6)>1 || road.distance>city.roads[road.road].edgeRadius();
}

// Flush edge lights and arrows lead from the start of the run-up to the toe.
// Amber is reserved for the powered stretch. Every ramp keeps the same rhythm.
void runwayMarks(Geo g,const City& city,const Cell& cell,const Jump& j) {
    // Ballast Cut has its own dock lights in NSSlip. The transfers have
    // finished decks, so they take only the boost marks.
    const bool transfer=&j>=&Jumps[27],powered=j.boost>0;
    if (&j==&Jumps[0] || (transfer && !powered)) return;
    const V2 across=right(j.direction),toCell=cellCenter(cell.x,cell.y)-j.toe.xy();
    if (std::abs(cross(j.direction,toCell))>CellSize) return;
    const auto axis=[&](float s){return j.toe.xy()+j.direction*s;};
    const auto p=[&](float s,float y) {
        const V2 at=axis(s)+across*y;
        float lo,hi,z,slope;
        if (!j.extension(city,s,lo,hi,z,slope)) z=transfer ? Shelf : city.landHeight(at);
        return V3{at,z+.018f};
    };
    const float half=j.width*.5f,edge=half-.22f;
    const auto open=[&](float a,float b) {
        if (!owns(cell,axis((a+b)*.5f))) return false;
        if (transfer) return true;
        for (float s:{a,(a+b)*.5f,b})
            for (float y:{-half,0.f,half})
                if (!openPaving(city,axis(s)+across*y)) return false;
        return true;
    };
    const auto bar=[&](float a,float b,float y,float width,Mat m) {
        const float r=width*.5f;
        g.quad(p(a,y-r),p(b,y-r),p(b,y+r),p(a,y+r),m);
    };
    const float wing=edge-.38f,sweep=std::min(5.f,wing*1.4f);
    const auto arrow=[&](float s,float stroke,Mat m) {
        if (!open(s,s+sweep+stroke)) return;
        const V3 a=p(s+sweep,0),b=p(s+sweep+stroke,0);
        g.quad(p(s,-wing),p(s+stroke,-wing),b,a,m);
        g.quad(a,b,p(s+stroke,wing),p(s,wing),m);
    };

    constexpr float start=Jump::powerStart,finish=Jump::powerEnd;
    if (powered) {
        constexpr Mat amber=lit(0xff990f,3.8f);
        for (int i=0;i<6;++i) {
            const float a=lerp(start,finish,i/6.f),b=lerp(start,finish,(i+1)/6.f);
            if (!open(a,b)) continue;
            for (float side:{-1.f,1.f}) bar(a,b,side*edge,.20f,amber);
        }
        for (float s:{-42.f,-29.f,-16.f}) arrow(s,1.35f,amber);
    }
    if (transfer) return;

    constexpr Mat cyan=lit(0x75e6ff,2.9f);
    constexpr Mat white{0xffefd0,.44f,.04f,.58f};
    // Stay just outside the painted edge of the two freight lanes.
    const float line=j.compact() ? edge : half-.07f;
    constexpr float dash=4,pitch=12;
    const float from=-std::min(j.runup,260.f); // Long enough to line up, however far away the street is.
    for (float b=powered ? start-8 : finish;b-dash>=from;b-=pitch) {
        if (!open(b-dash,b)) continue;
        for (float side:{-1.f,1.f}) bar(b-dash,b,side*line,.20f,cyan);
    }
    if (!j.compact()) return; // Freight lanes already carry arrows and stencils.
    // Three bright heads open the run-up, answering the amber three at its end.
    for (float s:{0.f,13.f,26.f}) arrow(from+s,1.35f,cyan);
    for (float s=powered ? -102.f : -42.f;s>from+42;s-=60) arrow(s,.8f,white);
}

// Short service ramps use a pair of recessed tread chevrons and a closed
// steel heel. They fit in a service lane without the long launch trestles.
void kicker(Geo g,const Jump& j,int detail,Mat paint,Mat lens,Mat tread) {
    const float half=.5f*j.width;
    const float inset=half-.12f;
    const auto p=[&](float x,float y) {return V3{x,y,j.rise(x)};};
    const Mat bar{0xf0e8d9,.59f,.07f,.58f,Surface::Marking}; // Match the long ramps' arrows.
    const int step=detail==0 ? 1 : 2;
    for (float side:{-1.f,1.f}) {
        const float y=side*half,edge=side*inset;
        auto panel=[&](float x,float end,float a,float b,Mat m) {
            V3 u=p(x,edge),v=p(end,edge),w=p(b,0),t=p(a,0);
            if (side>0) {std::swap(u,t); std::swap(v,w);}
            g.quad(u,v,w,t,m,{(end-x)*.46f,.94f});
        };
        for (float s=0;s<j.lead;s+=step) {
            const float end=std::min(s+step,j.lead);
            panel(s,end,s,end,tread);
        }
        const float x=j.lead;
        const float unitRun=(j.length-x)/6;
        auto band=[&](float a,float b,float c,float d,Mat m) {
            panel(x+a*unitRun,x+b*unitRun,x+c*unitRun,x+d*unitRun,m);
        };
        band(0,1,0,2,tread);
        band(1,1.55f,2,2.55f,bar);
        band(1.55f,3,2.55f,4,tread);
        band(3,3.55f,4,4.55f,bar);
        panel(x+3.55f*unitRun,j.length,x+4.55f*unitRun,j.length,tread);
        for (float s=0;s<j.length;) {
            const float next=s<j.lead ? std::min(s+step,j.lead) : j.length;
            const V3 a=p(s,y),b=p(next,y),c=p(next,edge),d=p(s,edge);
            const Mat color=s>=j.lead || s<2 ? lens : paint;
            if (side>0) g.quad(d,c,b,a,color);
            else g.quad(a,b,c,d,color);
            V3 low{s,y,0},far{next,y,0};
            if (s==0) {
                if (side>0) g.tri(a,b,far,paint);
                else g.tri(a,far,b,paint);
            } else if (side>0) g.quad(a,b,far,low,paint);
            else g.quad(low,far,b,a,paint);
            s=next;
        }
        if (!detail) for (float fraction:{.5f,10.f/14,13.f/14}) {
            const float u=j.length*fraction;
            const float h=j.rise(u);
            g.box({u,y,.50f*h},{.09f,.05f,.88f*h},zinc);
            g.box({u,y+side*.03f,h*.71f},{.092f,.021f,.105f},stop);
        }
    }
    const float l=j.length,h=j.rise(l);
    g.quad({l,-half,0},{l,half,0},p(l,half),p(l,-half),girder);
    if (detail<2) {
        for (float side:{-1.f,1.f}) {
            g.box({l+.014f,side*(half-.13f),h*.5f},{.028f,.16f,h-.12f},paint);
            g.box({l+.034f,side*(half-.13f),h-.22f},{.015f,.12f,.19f},stop);
        }
        g.box({l+.01f,0,h-.10f},{.02f,2*half-.46f,.072f},zinc);
    }
}

// Chord error on the parabolic lead is grade * step^2 / (8 * lead).
// Keep the rim, liner and running plate on the same stations at each LOD.
float leadStep(const Jump& j,int detail) {
    const float step=std::sqrt(.016f*j.lead/j.grade);
    return clamp(std::floor(step),1.f,2.f)*(1<<detail);
}

void runningPlate(Geo g,const Jump& j,int detail,Mat lens,Mat tread) {
    const float w=j.width*.5f,track=w-.24f;
    constexpr Mat stripe{0xffefd0,.44f,.04f,.58f,Surface::Marking};
    auto panel=[&](float a,float b,float c,float d,float left,float rightEdge,Mat finish) {
        g.panel(j.at(a,left),j.at(b,left),j.at(c,rightEdge),j.at(d,rightEdge),finish,
                V2{a,left}*.25f,V2{b,left}*.25f,V2{c,rightEdge}*.25f,V2{d,rightEdge}*.25f);
    };
    auto edges=[&](float a,float b,Mat m) {
        panel(a,b,b,a,-w,-track,m);
        panel(a,b,b,a,track,w,m);
    };
    const float step=leadStep(j,detail);
    const float lensRun=std::max(step,2*leadStep(j,0));
    const Mat worn{tint(tread.color,.84f),.41f,0,0,Surface::Asphalt};
    constexpr Mat grip{0xa6aca9,.50f,.52f,.075f,Surface::Metal};
    const int joints=std::max(2,int(j.lead/10));
    for (float s=0;s<j.lead;s+=step) {
        const float end=std::min(s+step,j.lead);
        edges(s,end,int(s/lensRun)%2 ? girder : lens);
        if (detail) {
            panel(s,end,end,s,-track,track,tread);
            continue;
        }
        // Cut the zinc strip out of this chord, sharing its edge with the
        // wheel paths. Sampling the parabola again would split the joint.
        const bool joint=end<j.lead && int(s*(joints+1)/j.lead)!=int(end*(joints+1)/j.lead);
        const float cut=joint ? end-.10f : end;
        const auto seam=[&](float y) {
            return lerp(j.at(s,y),j.at(end,y),(cut-s)/(end-s));
        };
        const auto lane=[&](float a,float b,Mat m) {
            g.panel(j.at(s,a),seam(a),seam(b),j.at(s,b),m,
                    V2{s,a}*.25f,V2{cut,a}*.25f,V2{cut,b}*.25f,V2{s,b}*.25f);
        };
        lane(-track,-1.05f,tread);
        lane(-1.05f,-.71f,worn);
        lane(-.71f,.71f,tread);
        lane(.71f,1.05f,worn);
        lane(1.05f,track,tread);
        if (joint) g.quad(seam(-track),j.at(end,-track),j.at(end,track),seam(track),
                          grip,{.18f,track*2});
    }

    // Skew the centre knots only on the constant grade. Ease the point
    // back to a square edge across the last few metres before takeoff.
    float edge=j.lead,point=edge;
    auto band=[&](float end,float tip,Mat paint,Mat border) {
        panel(edge,end,tip,point,-track,0,paint);
        panel(point,tip,end,edge,0,track,paint);
        edges(edge,end,border);
        edge=end;
        point=tip;
    };
    constexpr float margin=3,sweep=2.5f,stroke=1.5f;
    const float run=j.length-j.lead;
    const float gap=(run-2*margin-sweep-3*stroke)*.5f;
    if (gap>0) {
        band(j.lead+margin,j.lead+margin+sweep,tread,lens);
        for (int i=0;i<3;++i) {
            band(edge+stroke,point+stroke,stripe,girder);
            if (i<2) band(edge+gap,point+gap,tread,lens);
        }
    } else {
        band(j.lead+.16f*run,j.lead+.60f*run,tread,lens);
        band(j.lead+.40f*run,j.lead+.84f*run,stripe,girder);
    }
    band(j.length,j.length,tread,lens);
}

// Recessed weather panels behind a row of alternating compression braces.
// At middle distance keep just the outward faces of the steelwork.
void trestle(Geo g,const Jump& j,float side,Mat enamel,Mat lens,int detail) {
    const float w=j.width*.5f,y=side*(w-.15f),end=j.length-.36f;
    // Start when there is room below the flange for a foot and diagonal.
    const float start=std::sqrt(2*.60f*j.lead/j.grade);
    const int bays=int(std::ceil((end-start)/std::max(4.6f,j.rise(end))));
    const float pitch=(end-start)/bays;
    auto brace=[&](V3 a,V3 b,float width,float depth,Mat finish) {
        if (!detail) {
            g.beam(a,b,width,depth,finish);
            return;
        }
        const V3 normal{0,side,0};
        const V3 offset=unit(cross(normal,b-a))*(depth*.5f);
        a+=normal*(width*.5f);
        b+=normal*(width*.5f);
        g.quad(a-offset,b-offset,b+offset,a+offset,finish);
    };
    brace({start-.12f,y,.099f},{end+.12f,y,.099f},.23f,.19f,girder);
    for (int i=0;i<=bays;++i) {
        const float x=start+i*pitch,h=j.rise(x)-flange;
        if (detail) brace({x,y,0},{x,y,h},.19f,.2f,enamel);
        else g.box({x,y,h*.5f+.01f},{.2f,.19f,h+.02f},enamel);
        if (i<bays) {
            float low=x,high=x+pitch;
            if (i%2) std::swap(low,high);
            brace({low,y,.18f},{high,y,j.rise(high)-flange-.08f},.13f,.16f,zinc);
        }
        if (detail) continue;
        g.box({x,y,.124f},{.42f,.27f,.21f},zinc);
        if (i==0) continue;
        g.box({x,y,h-.125f},{.41f,.26f,.265f},girder);
        for (float offset:{-.14f,.14f}) {
            // Zinc heads on the fishplate. Only the hexagonal face is exposed.
            V3 center{x+offset,side*(w-.01f),h-.13f},u{.034f*side,0,0},v=Up*.029f;
            g.quad(center-u*.5f-v,center-u*.5f+v,center+u*.5f+v,center+u*.5f-v,zinc);
            g.tri(center-u,center-u*.5f+v,center-u*.5f-v,zinc);
            g.tri(center+u,center+u*.5f-v,center+u*.5f+v,zinc);
        }
        g.box({x,side*(w-.017f),h-.13f},{.16f,.028f,.08f},lens);
    }
}

// Reverse traffic sees a shuttered freight gate and red clearance lamps.
void endGate(Geo g,const Jump& j,Mat enamel,int detail) {
    const float w=j.width*.5f-(detail==2 ? 0.f : .27f),x=j.length-.17f,h=j.rise(x)-flange;
    auto plate=[&](float depth,float y,float z,float width,float height,Mat paint) {
        V3 a{x+depth,y-.5f*width,z-.5f*height},u{0,width,0},v=Up*height;
        g.quad(a,a+u,a+u+v,a+v,paint,{width*.5f,height*.5f});
    };
    if (detail==2) {
        const float height=j.rise(j.length),band=height-.77f;
        plate(.17f,0,(band-.35f)*.5f,w*2,band-.35f,shadow);
        plate(.17f,0,height-.21f,w*2,.42f,enamel);
        plate(.17f,0,band,2*w-1.28f,.70f,shadow);
        for (float side:{-1.f,1.f}) {
            plate(.17f,side*(w-.53f),band,.22f,.70f,stop);
            plate(.17f,side*(w-.21f),band,.42f,.70f,shadow);
        }
        return;
    }
    plate(0,0,.5f*h,w*2,h,shadow);
    for (float side:{-1.f,1.f}) {
        plate(.13f,side*(w-.26f),h-.53f,.21f,.69f,stop);
        g.box({x+.052f,side*(w-.26f),h*.5f},{.12f,.36f,h-.06f},enamel);
        if (!detail) {
            g.box({x+.07f,side*(w-.26f),.52f},{.16f,.44f,.87f},rubber());
            for (int i=0;i<3;++i)
                plate(.157f,side*(w-.26f),.29f+i*.22f,.32f,.073f,lit(0xffb945,.68f));
        }
    }
    g.box({x+.05f,0,h-.57f},{.14f,2*w-.9f,.73f},enamel);
    if (detail) return;
    g.text({x+.13f,0,h-.57f},{0,-1,0},Up,j.name,.31f,lit(0xfff3d6,.56f));
    for (float z=.23f;z<h-1.04f;z+=.29f)
        g.box({x+.021f,0,z},{.055f,2*w-.85f,.09f},girder);

    // Lantern's six-foot flood line, a chipped lift square from a Kiln
    // fish van, and the brass laundry ticket at the Northline depot.
    if (&j==&Jumps[0]) {
        plate(.054f,0,1.829f,2*w-.95f,.104f,{0x308ddb,.49f,.12f,.24f});
    } else if (&j==&Jumps[1]) {
        const V3 a{x+.055f,.95f,1.28f},u{0,.43f,0},v=Up*.43f;
        const Mat paint{0xf6efe3,.47f,0,.31f,Surface::Marking};
        g.quad(a,a+u,a+u+v,a+v+u*.29f,paint);
        g.tri(a,a+v+u*.29f,a+v*.73f,paint);
    } else if (&j==&Jumps[2]) {
        plate(.055f,0,1.5f,.78f,.39f,steel(0xd1a16a,.38f));
        g.text({x+.063f,0,1.5f},{0,-1,0},Up,"814",.28f,shadow);
    }
}

void launchFrame(Geo g,const Jump& j,Mat enamel,Mat lens,int detail) {
    const float w=j.width*.5f,inner=w-.27f,end=j.length-.17f;
    auto rim=[&](float x,float y) { return V3{x,y,j.rise(x)}; };
    const V3 drop=Up*flange;
    // The curved shoe tapers into the shelf. Beyond the bend one planar
    // soffit carries the lip, including the overhang above the gate.
    const float step=leadStep(j,detail);
    for (float x=0;x<j.length;) {
        const float next=x<j.lead ? std::min(x+step,j.lead) : j.length;
        for (float side:{-1.f,1.f}) {
            V3 a=rim(x,w*side),b=rim(next,w*side);
            if (side>0) std::swap(a,b);
            if (detail==2) {
                g.quad({a.xy(),0},{b.xy(),0},b,a,enamel,{(next-x)*.5f,1});
                continue;
            }
            V3 lowerA=a-drop,lowerB=b-drop;
            lowerA.z=std::max(0.f,lowerA.z);
            lowerB.z=std::max(0.f,lowerB.z);
            g.quad(lowerA,lowerB,b,a,enamel,{(next-x)*.5f,.12f});
            const float far=std::min(next,end);
            V3 p=rim(x,inner*side)-drop,q=rim(far,inner*side)-drop;
            if (q.z<=0) continue;
            p.z=std::max(0.f,p.z);
            if (side>0) std::swap(p,q);
            g.quad({p.xy(),0},{q.xy(),0},q,p,shadow,{(far-x)*.5f,1});
        }
        if (detail!=2 && j.rise(next)>flange) {
            V3 nearEdge=rim(x,w)-drop,farEdge=rim(next,w)-drop;
            nearEdge.z=std::max(0.f,nearEdge.z);
            const V3 across{0,-2*w,0};
            g.quad(nearEdge,farEdge,farEdge+across,nearEdge+across,girder,{(next-x)*.5f,w});
        }
        x=next;
    }
    if (detail<2) {
        V3 a=rim(j.length,-w),b=rim(j.length,w);
        g.quad(a-drop,b-drop,b,a,enamel,{w,.12f});
        for (float side:{-1.f,1.f}) trestle(g,j,side,enamel,lens,detail);
    }
    endGate(g,j,enamel,detail);
}

} // namespace

void launchGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    if (out.mesh.layout) return;
    Geo g{out.mesh};
    for (const Jump& j:Jumps) {
        runwayMarks(g,city,cell,j);
        // Keep a wedge and its cladding together when the lead crosses a grid line.
        if (!owns(cell,j.marker())) continue;
        const bool quay=&j==&Jumps[0],kiln=&j==&Jumps[1],depot=&j==&Jumps[2];
        const Mat enamel{quay ? 0x316787u : kiln ? 0xb65429u : depot ? 0x386457u : 0x394551u,
                         quay ? .60f : .4f,.36f,.09f,Surface::Metal};
        const Mat tread{quay ? 0x89939bu : kiln ? 0x918882u : 0x77818bu,.44f,0,0,Surface::Asphalt};
        const Mat lens=lit(quay ? 0x5be8ffu : kiln ? 0xffac3fu : depot ? 0x88ffd2u : 0xaeeeffu,2.9f);
        const Frame base{j.toe,{j.direction,0},{right(j.direction),0},Up};
        if (j.compact()) {
            const RGB colors[]{0xe4a141,0x38bfae,0x56a8e2,0xfb7848,0xf38c48,0x4ad5cc,0xbcb0ef,0xf8bc62,0x56a8e2};
            const RGB color=colors[int(zoneAt(j.toe.xy()))];
            kicker(g.local(base),j,detail,{color,.48f,.37f,.05f,Surface::Metal},lit(color,1.82f),tread);
            continue;
        }
        runningPlate(g,j,detail,lens,tread);
        launchFrame(g.local(base),j,enamel,lens,detail);
    }
}

} // namespace night

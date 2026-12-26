#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat girder{0x374654,.45f,.57f,0,Surface::Metal};
constexpr Mat shadow{0x18232c,.64f,.26f,0,Surface::Metal};
constexpr Mat zinc=steel(0x9eafb0,.42f);
constexpr Mat stop=lit(0xff482e,3.2f);
constexpr float flange=.24f;
constexpr Mat cyan=lit(0x75e6ff,2.9f);

bool owns(const Cell& cell,V2 p) {
    return cellCoord(p.x)==cell.x && cellCoord(p.y)==cell.y;
}

template<class Point>
void chevron(Geo g,Point p,float s,float wing,float sweep,float stroke,Mat m) {
    const V3 a=p(s+sweep,0),b=p(s+sweep+stroke,0);
    g.quad(p(s,-wing),p(s+stroke,-wing),b,a,m);
    g.quad(a,b,p(s+stroke,wing),p(s,wing),m);
}

// Meet the actual back of the sidewalk, including the curved panels on Capstan Road.
// Each curb owns its part of the taper from the driveway to the full runway width.
void streetApproach(Geo g,const City& city,const Cell& cell,const Jump& j,float from) {
    constexpr Mat bed{0x77818b,.52f,0,0,Surface::Asphalt};
    const float half=j.width*.5f+.6f;
    auto pave=[&](V2 a,V2 b,V2 c,V2 d) {
        const auto point=[&](V2 v){return V3{v,city.landHeight(v)+.008f};};
        const auto uv=[&](V2 v){return (v-j.toe.xy())*.25f;};
        g.panel(point(a),point(b),point(c),point(d),bed,uv(a),uv(b),uv(c),uv(d));
    };
    for (float b=0;b>from;b-=8) {
        const float a=std::max(b-8,from);
        if (owns(cell,j.at(.5f*(a+b)).xy()))
            pave(j.at(a,-half).xy(),j.at(b,-half).xy(),j.at(b,half).xy(),j.at(a,half).xy());
    }
    if (len2(cellCenter(cell.x,cell.y)-j.entrance)>CellSize*CellSize) return;
    const Hit h=city.sample({j.entrance,6},j.road);
    if (h.road!=j.road) return;
    const float side=cross(h.tangent.xy(),j.direction)<0 ? -1.f : 1.f;
    const auto& cuts=city.roads[j.road].driveways;
    const auto cut=std::find_if(cuts.begin(),cuts.end(),[&](const Road::Driveway& d) {
        return d.side==side && std::abs(d.s-h.s)<.01f;
    });
    if (cut==cuts.end()) return;
    const float mouth=cut->width*.5f;
    const V2 out=right(unit(h.tangent.xy()))*side;
    const V2 across=right(out),edge=h.p.xy()+out*h.halfWidth;
    for (const Curb& curb:cell.curbs) {
        if (!curb.driveway) continue;
        const V2 a=curb.a.xy(),b=curb.b.xy();
        const float u=dot(a-edge,across),v=dot(b-edge,across);
        // The walk runs with traffic on its left, opposite the runway cross-axis.
        if (u<=v || u<=-mouth || v>=mouth) continue;
        if (len2(lerp(a,b,sat(u/(u-v)))-edge)>(mouth+1)*(mouth+1)) continue;
        const V2 backA=curb.backA.xy()+curb.runA,backB=curb.backB.xy()+curb.runB;
        const auto walk=[&](float y){return lerp(backA,backB,(u-y)/(u-v));};
        const auto strip=[&](float y){return j.at(from,y*half/mouth).xy();};
        const float left=std::max(-mouth,v),rightEdge=std::min(mouth,u);
        pave(walk(left),strip(left),strip(rightEdge),walk(rightEdge));

        // One head follows the turn. Short mouths share the first straight arrow.
        if (left>0 || rightEdge<=0) continue;
        const V2 turn=strip(0)-walk(0);
        const float run=len(turn);
        if (run<5) continue;
        const auto mark=[&](float s,float y) {
            const V2 at=walk(0)+turn*(s/run)+lerp(across,right(j.direction),s/run)*y;
            return V3{at,city.landHeight(at)+.018f};
        };
        chevron(g,mark,.5f*(run-3),1.85f,2.2f,.8f,cyan);
    }
}

// Bridge approaches already have pavement. Keep their boost marks at deck height.
void runwayMarks(Geo g,const City& city,const Cell& cell,const Jump& j) {
    const bool street=j.toe.z==Shelf,powered=j.boost>0;
    if (!street && !powered) return;
    const V2 toCell=cellCenter(cell.x,cell.y)-j.toe.xy();
    const float along=dot(toCell,j.direction);
    if (std::abs(cross(j.direction,toCell))>CellSize || along>CellSize || along<-j.runup-CellSize) return;
    const auto p=[&](float s,float y) {
        const V2 at=j.at(s,y).xy();
        float lo,hi,z,slope;
        if (street) z=city.landHeight(at);
        else if (!j.extension(city,s,lo,hi,z,slope)) z=j.toe.z;
        return V3{at,z+.018f};
    };
    const float half=j.width*.5f,edge=half-.22f;
    const auto mine=[&](float a,float b){return owns(cell,j.at((a+b)*.5f).xy());};
    const auto bar=[&](float a,float b,float y,float width,Mat m) {
        const float r=width*.5f;
        g.quad(p(a,y-r),p(b,y-r),p(b,y+r),p(a,y+r),m);
    };
    const float wing=edge-.38f,sweep=std::min(5.f,wing*1.4f);
    const auto arrow=[&](float s,float stroke,Mat m) {
        if (!mine(s,s+sweep+stroke)) return;
        chevron(g,p,s,wing,sweep,stroke,m);
    };

    constexpr float start=Jump::powerStart,finish=Jump::powerEnd;
    if (powered) {
        constexpr Mat amber=lit(0xff990f,3.8f);
        for (int i=0;i<6;++i) {
            const float a=lerp(start,finish,i/6.f),b=lerp(start,finish,(i+1)/6.f);
            if (!mine(a,b)) continue;
            for (float side:{-1.f,1.f}) bar(a,b,side*edge,.20f,amber);
        }
        for (float s:{-42.f,-29.f,-16.f}) arrow(s,1.35f,amber);
    }
    if (!street) return;

    // Leave the first two metres for the taper even when the start sits on the walk.
    const float from=2-j.runup;
    streetApproach(g,city,cell,j,from);
    constexpr Mat white{0xffefd0,.44f,.04f,.58f};
    const float until=powered ? start : finish;
    for (float b=until-4;b-4>=from;b-=12) {
        if (!mine(b-4,b)) continue;
        for (float side:{-1.f,1.f}) bar(b-4,b,side*edge,.20f,cyan);
    }
    for (float s=from+1;s<from+30 && s+sweep+2<until;s+=13) arrow(s,1.35f,cyan);
    for (float s=until-52;s>from+42;s-=60) arrow(s,.8f,white);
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
    Mat worn=tread;
    if (tread.surface==Surface::Asphalt) {worn.color=tint(tread.color,.84f);worn.rough=.41f;}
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

    if (j.lead>=j.length) return;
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
        constexpr Mat enamel{0x394551,.4f,.36f,.09f,Surface::Metal};
        constexpr Mat tread{0x77818b,.44f,0,0,Surface::Asphalt};
        constexpr Mat lens=lit(0xaeeeff,2.9f);
        const Frame base{j.toe,{j.direction,0},{right(j.direction),0},Up};
        runningPlate(g,j,detail,lens,tread);
        launchFrame(g.local(base),j,enamel,lens,detail);
    }
}

} // namespace night

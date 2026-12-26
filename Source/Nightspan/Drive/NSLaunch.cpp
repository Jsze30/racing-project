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

// The street owns the lowered walk and its falling apron. Continue its asphalt
// projection from the foot of the apron all the way to the launch plate.
void streetApproach(Geo g,const City& city,const Cell& cell,const Jump& j,float from,float until,float edge) {
    constexpr Mat bed{0x9da3af,.39f,0,0,Surface::Asphalt};
    constexpr Mat white{0xe5e4d9,.42f,0,.065f,Surface::Marking};
    const float half=j.width*.5f+.6f;
    const V2 origin=cellCenter(cell.x,cell.y);
    auto pave=[&](V2 a,V2 b,V2 c,V2 d) {
        const auto point=[&](V2 v){return V3{v,city.landHeight(v)+.008f};};
        const auto uv=[&](V2 v){return (v-origin)*.25f;};
        g.panel(point(a),point(b),point(c),point(d),bed,uv(a),uv(b),uv(c),uv(d));
    };
    for (float b=0;b>from;b-=8) {
        const float a=std::max(b-8,from);
        if (owns(cell,j.at(.5f*(a+b)).xy()))
            pave(j.at(a,-half).xy(),j.at(b,-half).xy(),j.at(b,half).xy(),j.at(a,half).xy());
    }

    // Sample the painted columns of the street stripe texture, with the
    // long axis running along the curve and continuing down the straight.
    const auto stripe=[&](V2 a,V2 b,V2 normalA,V2 normalB,float start,float end) {
        const auto point=[&](V2 p){return V3{p,city.landHeight(p)+.018f};};
        const V2 u=normalA*Road::stripeHalfWidth,v=normalB*Road::stripeHalfWidth;
        const float lo=start/3.2f,hi=end/3.2f;
        g.panel(point(a-u),point(b-v),point(b+v),point(a+u),white,
                {.336f,lo},{.336f,hi},{.738f,hi},{.738f,lo});
    };
    const auto straight=[&](float a,float b,float y) {
        if (!owns(cell,j.at((a+b)*.5f).xy())) return;
        stripe(j.at(a,y).xy(),j.at(b,y).xy(),right(j.direction),right(j.direction),a,b);
    };
    for (float b=until;b>from;b-=8)
        for (float side:{-1.f,1.f}) straight(std::max(b-8,from),b,side*edge);
    for (float s=until-2*Road::dashPeriod;s>from+3;s-=Road::dashPeriod) straight(s,s+3.05f,0);

    // A single tile owns both returns, even when the cut crosses a tile edge.
    if (!owns(cell,j.entrance)) return;
    const Hit h=city.sample({j.entrance,6},j.road);
    if (h.road!=j.road) return;
    const float side=cross(h.tangent.xy(),j.direction)<0 ? -1.f : 1.f;
    const float mouth=j.mouthWidth()*.5f;
    const V2 out=right(unit(h.tangent.xy()))*side;
    const V2 across=right(out),rim=h.p.xy()+out*h.halfWidth;
    std::vector<V2> seam;
    for (int y=cell.y-1;y<=cell.y+1;++y) for (int x=cell.x-1;x<=cell.x+1;++x) {
        const auto owner=city.cells.find(cellKey(x,y));
        if (owner==city.cells.end()) continue;
        for (const Curb& curb:owner->second.curbs) {
            if (!curb.driveway || curb.heightA>Curb::entrance || curb.heightB>Curb::entrance) continue;
            const V2 a=curb.a.xy(),b=curb.b.xy(),mid=(a+b)*.5f-rim;
            if (dot(a-b,across)<=0 || std::abs(dot(mid,across))>mouth+.5f || std::abs(dot(mid,out))>2) continue;
            seam.push_back(curb.backA.xy()+curb.runA);
            seam.push_back(curb.backB.xy()+curb.runB);
        }
    }
    std::sort(seam.begin(),seam.end(),[&](V2 a,V2 b){return dot(a-rim,across)<dot(b-rim,across);});
    seam.erase(std::unique(seam.begin(),seam.end(),[](V2 a,V2 b){return len2(a-b)<.0001f;}),seam.end());
    if (seam.size()<2) return;

    // Fit each side independently. The inside of a turn follows the curb,
    // while an offset outside edge can sweep directly toward the runway.
    const auto bend=[&](float sign) {
        const V2 a=sign<0 ? seam.front() : seam.back(),d=j.at(from,sign*half).xy();
        const V2 inward=unit((sign<0 ? seam[1] : seam[seam.size()-2])-a);
        const float run=cross(d-a,inward)/cross(j.direction,inward);
        const float flare=std::max(0.f,dot(d-j.direction*run-a,inward));
        const V2 b=a+inward*(.55f*flare)+j.direction*(run*lerp(.35f,.07f,smooth(0,5,flare)));
        const V2 c=d-j.direction*(.48f*run);
        return [=](float t) {
            const V2 mid=lerp(b,c,t),u=lerp(lerp(a,b,t),mid,t),v=lerp(mid,lerp(c,d,t),t);
            return std::pair{lerp(u,v,t),right(unit(v-u))};
        };
    };
    const auto leftBend=bend(-1),rightBend=bend(1);
    auto left=leftBend(0),rightEdge=rightBend(0);
    const V2 span=seam.back()-seam.front();
    auto row=seam;
    constexpr int steps=16;
    for (int i=1;i<=steps;++i) {
        const float t=float(i)/steps;
        const auto nextLeft=leftBend(t),nextRight=rightBend(t);
        // Keep Capstan's curved seam until the whole row clears the walk.
        // A straight chord between the two corners would cut across it.
        V2 prev=nextLeft.first;
        for (std::size_t k=1;k<seam.size();++k) {
            const V2 delta=seam[k]-seam.front();
            const float f=dot(delta,span)/len2(span);
            const V2 next=lerp(nextLeft.first,nextRight.first,f)+(delta-span*f)*smooth(1,0,t);
            pave(row[k-1],prev,next,row[k]);
            row[k-1]=prev;
            prev=next;
        }
        row.back()=nextRight.first;
        const auto guide=[&](auto a,auto b,float sign) {
            const float inset=sign*(half-edge);
            const float run=len(j.at(from,sign*half).xy()-(sign<0 ? seam.front() : seam.back()));
            const float end=from-(1-t)*run;
            stripe(a.first-a.second*inset,b.first-b.second*inset,a.second,b.second,end-run/steps,end);
        };
        guide(left,nextLeft,-1);
        guide(rightEdge,nextRight,1);
        left=nextLeft;
        rightEdge=nextRight;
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

    // Helix starts almost on the apron. Borrow the first ten metres of
    // level runway for the curve, finishing before the powered section.
    const float until=powered ? start : finish;
    const float from=std::min(10-j.runup,until);
    streetApproach(g,city,cell,j,from,until,edge);
    if (until-from>sweep+5) arrow(until-sweep-3,.85f,cyan);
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

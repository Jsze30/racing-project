#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat girder{0x374654,.45f,.57f,0,Surface::Metal};
constexpr Mat shadow{0x18232c,.64f,.26f,0,Surface::Metal};
constexpr Mat zinc=steel(0x9eafb0,.42f);
constexpr Mat stop=lit(0xff482e,3.2f);
constexpr float flange=.24f;

// The edge lenses and three swept arrows replace pieces of the running surface.
// Even at a grazing angle there is no second layer competing for depth.
// Short service ramps use a pair of recessed tread chevrons and a closed
// steel heel. They fit in a service lane without the long launch trestles.
void kicker(Geo g,const Jump& j,int detail,Mat paint,Mat lens,Mat tread) {
    const float half=.5f*j.width;
    const float inset=half-.12f;
    const auto p=[&](float x,float y) {return V3{x,y,j.rise(x)};};
    const Mat bar{0xf0e8d9,.59f,.07f,.28f,Surface::Marking};
    const int step=detail==0 ? 1 : 2;
    for (float side:{-1.f,1.f}) {
        const float y=side*half,edge=side*inset;
        auto panel=[&](float x,float end,float a,float b,Mat m) {
            V3 u=p(x,edge),v=p(end,edge),w=p(b,0),t=p(a,0);
            if (side>0) {std::swap(u,t); std::swap(v,w);}
            g.quad(u,v,w,t,m,{(end-x)*.46f,.94f});
        };
        for (int s=0;s<j.lead;s+=step) panel(s,s+step,s,s+step,tread);
        const float x=j.lead;
        panel(x,x+1,x,x+2,tread);
        panel(x+1,x+1.55f,x+2,x+2.55f,bar);
        panel(x+1.55f,x+3,x+2.55f,x+4,tread);
        panel(x+3,x+3.55f,x+4,x+4.55f,bar);
        panel(x+3.55f,j.length,x+4.55f,j.length,tread);
        for (float s=0;s<j.length;) {
            const float next=s<j.lead ? s+step : j.length;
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
        if (!detail) for (float u:{7.f,10.f,13.f}) {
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
    const int step=detail ? 2 : 1;
    for (int s=0;s<j.lead;s+=step) {
        panel(s,s+step,s+step,s,-track,track,tread);
        edges(s,s+step,s%4<2 ? lens : girder);
    }

    // Skew the centre knots only on the constant grade. Ease the point
    // back to a square edge across the last few metres before takeoff.
    float edge=j.lead,point=edge;
    auto band=[&](float end,float tip,Mat paint,Mat border,int pieces) {
        const float start=edge,apex=point;
        if (detail==2) pieces=1;
        for (int i=1;i<=pieces;++i) {
            float x=lerp(start,end,float(i)/pieces),y=lerp(apex,tip,float(i)/pieces);
            panel(edge,x,y,point,-track,0,paint);
            panel(point,y,x,edge,0,track,paint);
            edges(edge,x,border);
            edge=x;
            point=y;
        }
    };
    band(j.lead+3,j.lead+5.5f,tread,lens,3);
    for (int i=0;i<3;++i) {
        band(edge+1.5f,point+1.5f,stripe,girder,1);
        if (i<2) band(edge+3.5f,point+3.5f,tread,lens,2);
    }
    band(j.length,j.length,tread,lens,int(std::ceil((j.length-edge)*.5f)));
}

// Recessed weather panels behind a row of alternating compression braces.
// At middle distance keep just the outward faces of the steelwork.
void trestle(Geo g,const Jump& j,float side,Mat enamel,Mat lens,int detail) {
    const float w=j.width*.5f,y=side*(w-.15f),end=j.length-.36f;
    const float start=j.lead-2,pitch=(end-start)/5;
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
    for (int i=0;i<=5;++i) {
        const float x=start+i*pitch,h=j.rise(x)-flange;
        if (detail) brace({x,y,0},{x,y,h},.19f,.2f,enamel);
        else g.box({x,y,h*.5f+.01f},{.2f,.19f,h+.02f},enamel);
        if (i<5) {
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
    } else {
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
    for (float x=0;x<j.length;) {
        const float next=x<j.lead ? x+(detail ? 2.f : 1.f) : j.length;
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

void launchGeometry(Tile& out,const City&,const Cell& cell,int detail) {
    // One owner even where Station Freight crosses the grid at its lead.
    for (const Jump& j:Jumps) {
        if (cellCoord(j.toe.x)!=cell.x || cellCoord(j.toe.y)!=cell.y) continue;
        // Salt-worn ferry blue, kiln oxide and the depot's newer enamel.
        const bool quay=&j==&Jumps[0],kiln=&j==&Jumps[1];
        const Mat enamel{quay ? 0x316787u : kiln ? 0xb65429u : 0x386457u,
                         quay ? .60f : .4f,.36f,.09f,Surface::Metal};
        const Mat tread{quay ? 0x89939bu : kiln ? 0x918882u : 0x77818bu,.44f,0,0,Surface::Asphalt};
        const Mat lens=lit(quay ? 0x5be8ffu : kiln ? 0xffac3fu : 0x88ffd2u,2.9f);
        Geo g{out.mesh};
        if (j.compact()) {
            const RGB colors[]{0xe4a141,0x38bfae,0x56a8e2,0xfb7848,0xf38c48,0x4ad5cc,0xbcb0ef,0xf8bc62};
            const RGB color=colors[int(zoneAt(j.toe.xy()))];
            const Frame base{j.toe,{j.direction,0},{right(j.direction),0},Up};
            kicker(g.local(base),j,detail,{color,.48f,.37f,.05f,Surface::Metal},lit(color,1.82f),tread);
            continue;
        }
        runningPlate(g,j,detail,lens,tread);
        launchFrame(g.local(Frame{j.toe,{j.direction,0},{right(j.direction),0},Up}),j,enamel,lens,detail);
    }
}

} // namespace night

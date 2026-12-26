#include "NSMesh.h"

namespace night {
namespace {

constexpr const Jump& crossing=Jumps[2];
constexpr Mat hull{0x245463,.42f,.45f,.09f,Surface::Metal};
constexpr Mat keel{0x223441,.56f,.48f,0,Surface::Metal};
constexpr Mat porcelain{0xd8d7cb,.38f,.35f,.14f,Surface::Metal};
constexpr Mat caisson{0x899195,.7f,0,0,Surface::Concrete};
constexpr Mat tread{0x89939b,.44f,0,0,Surface::Asphalt};
constexpr Mat white{0xf3e8cf,.48f,.04f,.33f,Surface::Marking};
constexpr Mat channel=lit(0x5be8ff,2.9f);
constexpr Mat phosphor=lit(0xffb456,3.4f);
constexpr float depth=1.f;
constexpr float railWidth=.32f;
constexpr float railTop=.91f;

// Stations run west. The cross section is symmetric about the ferry line.
// Only the foundation continues past station zero, level under the steel shoe.
V3 deckEdge(const City& city,float s) {
    float lo,hi,z,slope;
    if (!crossing.extension(city,s,lo,hi,z,slope))
        return {s,crossing.width*.5f,crossing.toe.z};
    // Separate the flat apron from the original quay paving at the turn.
    return {s,(hi-lo)*.5f,std::max(z,Shelf+.016f)};
}

float insideRail(V3 p) {
    return lerp(p.y-railWidth,crossing.width*.5f,sat(1+p.x/50));
}

// White porcelain above a dark rub rail. The inboard line, including the
// short funnel to the narrower plate, is also the collision chord.
void sideRail(Geo g,V3 a,V3 b,float side,int detail) {
    const V3 p{a.x,side*insideRail(a),a.z},q{b.x,side*insideRail(b),b.z};
    const V3 out{0,side*railWidth,0};
    if (g.mesh.layout) {
        const V2 along=q.xy()-p.xy();
        const float length=len(along);
        const int count=std::max(1,int(std::ceil((q.z-p.z)/.15f)));
        Geo row=g.local({p.xy(),0},heading(along));
        for (int i=0;i<count;++i) {
            const float low=lerp(p.z,q.z,float(i)/count);
            const float high=lerp(p.z,q.z,float(i+1)/count)+railTop;
            row.fixture({length/count,railWidth},high-low,
                        {(i+.5f)*length/count,side*railWidth*.5f,low});
        }
        return;
    }
    auto rail=[&](float low,float high,Mat paint) {
        const V3 start=p+Up*low,end=q+Up*low,rise=Up*(high-low);
        V3 u=start,v=end;
        if (side<0) std::swap(u,v);
        g.quad(u,v,v+rise,u+rise,paint);
        g.quad(v+out,u+out,u+out+rise,v+out+rise,paint);
        g.quad(u+rise,v+rise,v+out+rise,u+out+rise,paint);
        if (low>0) g.quad(u+out,v+out,v,u,keel);
        if (a.x==-crossing.runup || b.x==0) {
            const V3 cap=a.x==-crossing.runup ? start : end;
            const Mat lens=a.x==-crossing.runup ? phosphor : hull;
            if ((side>0)==(b.x==0)) g.quad(cap,cap+out,cap+out+rise,cap+rise,lens);
            else g.quad(cap+out,cap,cap+rise,cap+out+rise,lens);
        }
    };
    rail(0,.27f,hull);
    rail(.74f,railTop,porcelain);
    if (detail==2) return;
    // Fixed pitch keeps the uprights in phase through changes of grade and LOD.
    for (float s=5*std::ceil((a.x-2.5f)/5)+2.5f;s<b.x;s+=5) {
        V3 post=lerp(p,q,(s-a.x)/(b.x-a.x))+out*.5f;
        g.box(post+Up*.50f,{.18f,.22f,.52f},hull);
        if (!detail) {
            g.box(post+V3{-.096f,0,.58f},{.018f,.17f,.19f},channel);
            g.box(post+Up*.31f,{.34f,.28f,.09f},keel);
        }
    }
}

void spanPanel(Geo g,V3 a,V3 b,int detail) {
    const bool approach=a.x<0;
    const bool guarded=approach && a.x>=-crossing.runup;
    const bool banked=guarded && b.x<=-410;
    if (guarded)
        for (float side:{-1.f,1.f}) sideRail(g,a,b,side,detail);
    if (g.mesh.layout) {
        // The low end stands on retaining walls, closed by the first pier.
        if (banked) for (float side:{-1.f,1.f})
            g.fixture({b.x-a.x,railWidth},b.z-Shelf,{(a.x+b.x)*.5f,side*(a.y-railWidth*.5f),Shelf});
        return;
    }

    // Inset both edge lines into the pavement. Keep UVs continuous with
    // the launch plate, with a whole number of repeats removed per panel.
    const float origin=std::floor(a.x/64)*64;
    auto strip=[&](float left,float rightEdge,float farLeft,float farRight,Mat m) {
        g.panel({a.x,left,a.z},{b.x,farLeft,b.z},{b.x,farRight,b.z},{a.x,rightEdge,a.z},m,
                V2{a.x-origin,left}*.25f,V2{b.x-origin,farLeft}*.25f,
                V2{b.x-origin,farRight}*.25f,V2{a.x-origin,rightEdge}*.25f);
    };
    const float wa=insideRail(a)-.24f,wb=insideRail(b)-.24f;
    if (approach) {
        strip(-wa,wa,-wb,wb,tread);
        strip(-wa-.15f,-wa,-wb-.15f,-wb,white);
        strip(wa,wa+.15f,wb,wb+.15f,white);
        strip(-a.y,-wa-.15f,-b.y,-wb-.15f,keel);
        strip(wa+.15f,a.y,wb+.15f,b.y,keel);
    } else {
        strip(-a.y,a.y,-b.y,b.y,keel);
    }

    // Fold the web back under the edge. In the eastern ferry opening
    // even the lowest part of this box is above z11 at x -430.
    // At the toe keep the full shoe width until the two shoulders close.
    const V3 nearFoot{a.x,a.x==0 ? a.y : a.y-.55f,a.z-depth};
    const V3 farFoot{b.x,b.y-.55f,b.z-depth};
    auto mirror=[](V3 p){return V3{p.x,-p.y,p.z};};
    if (a.x==-490) g.quad(mirror(a),a,a-Up*.1f,mirror(a)-Up*.1f,hull);
    g.quad(nearFoot,farFoot,mirror(farFoot),mirror(nearFoot),keel);
    for (float side:{-1.f,1.f}) {
        V3 u=a,v=b,r=nearFoot,t=farFoot;
        if (side<0) {
            u=mirror(b); v=mirror(a); r=mirror(farFoot); t=mirror(nearFoot);
        }
        const V3 drop=Up*.38f;
        g.quad(u,v,v-drop,u-drop,hull);
        g.quad(u-drop,v-drop,t,r,keel);
        if (banked)
            g.quad(u-drop,v-drop,{v.xy(),Shelf-.5f},{u.xy(),Shelf-.5f},caisson);
        if (!detail && guarded) {
            const V3 offset{0,side*.018f,-.16f};
            g.quad(u+offset,v+offset,v+offset-Up*.07f,u+offset-Up*.07f,
                   int(a.x/10)%2 ? channel : porcelain);
        }
    }
    auto close=[&](V3 left,V3 rightEdge,V3 lowLeft,V3 lowRight) {
        const V3 drop=Up*.38f;
        g.quad(left-drop,rightEdge-drop,rightEdge,left,hull);
        g.quad(lowLeft,lowRight,rightEdge-drop,left-drop,keel);
    };
    if (b.x==0) {
        const V3 shoe{0,crossing.width*.5f,crossing.toe.z},base=shoe-Up*depth;
        close(mirror(b),mirror(shoe),mirror(farFoot),mirror(base));
        close(shoe,b,base,farFoot);
    }
    if (b.x==crossing.length) close(mirror(b),b,mirror(farFoot),farFoot);
}

// Keep the two 50 m navigation channels clear even at the ends of the caps.
// The piers on shore stand on the paving, with the final seat under the lip.
void ferryPier(Geo g,V3 edge,int detail) {
    const bool wet=edge.x>=-380 && edge.x<=-60;
    const float base=wet ? -1.5f : Shelf-.12f;
    const float seat=edge.z-depth;
    const float half=edge.y-.86f;
    Geo pier=g.local({edge.x,0,0});
    solidBox(pier,{0,0,seat-.32f},{2.9f,edge.y*2+.96f,1.06f},hull);
    solidBox(pier,{0,0,base+1.f},{3.2f,2*half+1.5f,2},caisson);
    for (float side:{-1.f,1.f}) {
        const float y=side*(half-.56f);
        solidBox(pier,{0,y,(base+1.96f+seat-.8f)*.5f},{2,1.38f,seat-.8f-base-1.96f},caisson);
        if (g.mesh.layout || detail==2) continue;
        pier.beam({0,side*.47f,base+1.94f},{0,y,seat-.93f},.47f,.61f,hull);
        pier.box({0,y,seat-1.05f},{2.25f,1.64f,.52f},keel);
        if (!detail && wet) {
            pier.box({0,y,1.23f},{2.12f,1.49f,.26f},porcelain);
            pier.box({0,y,1.61f},{2.12f,1.49f,.12f},hull);
        }
    }
}

// Two open bows rise from the pier caps. All the steel is outboard of
// the rub rails, with no overhead member across the view of West Quay.
void ferryBow(Geo g,const City& city,float start,int detail) {
    const V3 a=deckEdge(city,start),b=deckEdge(city,start+70);
    for (float side:{-1.f,1.f}) {
        const Mat signal=lit(side<0 ? 0xff3828 : 0x62e6ae,4.f);
        auto point=[&](float t) {
            V3 p=lerp(a,b,t);
            return V3{p.x,side*(p.y+.24f),p.z-.4f+30*t*(1-t)};
        };
        const int count=detail==2 ? 10 : 20;
        V3 u=point(0);
        for (int i=1;i<=count;++i) {
            const float t=float(i)/count;
            const V3 v=point(t);
            // Join the four faces at the same vertical section, even at
            // the crown where the illuminated inner edge turns downward.
            const V3 y{0,.17f,0},h=Up*.33f;
            g.quad(u-y+h,v-y+h,v+y+h,u+y+h,porcelain);
            g.quad(u+y-h,v+y-h,v-y-h,u-y-h,keel);
            g.quad(u-y-h,v-y-h,v-y+h,u-y+h,hull);
            g.quad(v+y-h,u+y-h,u+y+h,v+y+h,hull);
            if (detail<2) {
                const V3 inset{0,-side*.184f,.12f};
                V3 p=u+inset,q=v+inset;
                if (side<0) std::swap(p,q);
                g.quad(p,q,q+Up*.085f,p+Up*.085f,channel);
            }
            if (i<count && i%(count/10)==0) {
                V3 foot=deckEdge(city,v.x);
                foot.y=side*(foot.y+.03f);
                foot.z-=.24f;
                g.beam(foot,v,.12f,.13f,porcelain);
                if (detail<2) g.box(foot,{.54f,.42f,.44f},hull);
            }
            u=v;
        }
        for (V3 p:{point(0),point(1)}) {
            g.box(p+Up*.43f,{1.02f,.57f,2.06f},keel);
            g.box(p+Up*1.64f,{.83f,.45f,.43f},signal);
            if (!detail) g.box(p+Up*1.9f,{1.04f,.62f,.12f},porcelain);
        }
    }
}

// A repeater on the starboard pier still shows the sealed car slip's time.
void lastSailing(Geo g,V3 edge,int detail) {
    Geo sign=g.local({edge.x,edge.y+.11f,edge.z});
    solidBox(sign,{0,0,1.38f},{.38f,.4f,4.76f},hull);
    if (g.mesh.layout) return;
    sign.box({0,1.48f,3.73f},{.52f,3.64f,1.86f},keel);
    sign.text({-.28f,1.48f,3.5f},{0,1,0},Up,"00:40",1.06f,phosphor);
    if (detail==2) return;
    sign.text({-.28f,1.48f,4.31f},{0,1,0},Up,"LAST SAILING",.32f,lit(0xffebcf,1.25f));
    sign.box({-.08f,1.48f,4.68f},{.79f,3.8f,.11f},porcelain);
    sign.beam({0,0,1.27f},{0,2.55f,2.85f},.16f,.16f,hull);
    if (!detail) for (float y:{.15f,2.81f})
        sign.box({.29f,y,3.73f},{.11f,.09f,1.83f},steel());
}

} // namespace

void ferryJumpGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    if (cell.y!=cellCoord(crossing.toe.y)) return;
    auto owns=[&](float s){return cellCoord(crossing.toe.x+crossing.direction.x*s)==cell.x;};
    if (cell.x<cellCoord(crossing.at(crossing.length).x) ||
        cell.x>cellCoord(crossing.toe.x+490)) return;
    Geo g{out.mesh,{{crossing.toe.xy(),0},{crossing.direction,0},{right(crossing.direction),0},Up}};
    if (!out.mesh.layout && owns(-490)) {
        const V3 deck=deckEdge(city,-490);
        bridgeApproach(g,city,crossing,deck,insideRail(deck)-.24f,.15f,tread,white,keel,detail);
    }

    // Shared knots at both grade transitions, the abutment, guide taper
    // and toe. Midpoint ownership is independent of the visible detail tier.
    auto run=[&](float from,float to,float step) {
        for (float s=from;s<to;s+=step) {
            const float next=std::min(to,s+step);
            if (!owns((s+next)*.5f)) continue;
            V3 a=deckEdge(city,s);
            if (s==0) a.y=crossing.width*.5f;
            spanPanel(g,a,deckEdge(city,next),detail);
        }
    };
    run(-490,-430,5);
    run(-430,-410,10);
    run(-410,-365,9);
    run(-365,-235,5);
    run(-235,-50,10);
    run(-50,0,10);
    run(0,crossing.length,12);

    if (owns(-411)) {
        const V3 end=deckEdge(city,-410);
        // Seat under the deck web. The front bumper reaches the abutment
        // while the vehicle centre is still several metres down the grade.
        const float seat=end.z-depth;
        solidBox(g,{-411,0,(seat+Shelf)*.5f},{2,2*end.y-.04f,seat-Shelf},caisson);
    }
    for (float s:{-380.f,-310.f,-265.f,-220.f,-175.f,-130.f,-60.f,-20.f,25.f})
        if (owns(s)) ferryPier(g,deckEdge(city,s),detail);
    if (owns(-175)) lastSailing(g,deckEdge(city,-175),detail);
    if (out.mesh.layout) return;
    for (float s:{-380.f,-130.f})
        if (owns(s+35)) ferryBow(g,city,s,detail);
}

} // namespace night

#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat pavement{0x9da3af,.39f,0,0,Surface::Asphalt};
constexpr Mat whiteLine{0xe5e4d9,.42f,0,.065f,Surface::Marking};
constexpr Mat amberLine{0xf0b844,.42f,0,.055f,Surface::Marking};
constexpr float paintLift=.008f;
constexpr float dashPeriod=12.19f;

bool apron(const City& city,const Road& r) {
    return city.garage.road>=0 && &city.roads[city.garage.road]==&r;
}

bool branch(const City& city,const Road& r) {
    return r.oneWay || apron(city,r);
}

V2 outwardAxis(const Road& r,int node) {
    return unit((node==r.a ? r.tangent(0) : -r.tangent(r.length())).xy());
}

// A fork is an overlap along the through road, never a cross street.
// Straight deck changes likewise use a shared end row instead of a junction.
float mouth(const City& city,int node) {
    const Junction& j=city.nodes[node];
    if (j.roads.size()<2) return 0;
    float width=0;
    for (int id:j.roads) {
        const Road& r=city.roads[id];
        if (r.kind==Street::Express || (branch(city,r) && r.deck==Deck::Ground)) return 0;
        width=std::max(width,r.halfWidth);
    }
    if (j.roads.size()==2 && dot(outwardAxis(city.roads[j.roads[0]],node),
                                 outwardAxis(city.roads[j.roads[1]],node))<-.999f) return 0;
    // Downstream edge of the bar. Traffic stops at its upstream edge.
    return width+2.4f+2.f;
}

float cut(const Road& r,float distance) {
    return std::min(r.length()*.35f,distance);
}

} // namespace

float junctionSetback(const City& city,const Road& r,int node) {
    return cut(r,mouth(city,node));
}

namespace {

// Keep UVs small enough for half precision in a streamed tile. CellSize is an
// integer number of repeats, so the projection continues across every cut.
V2 asphaltUV(const Cell& cell,V3 p) {
    return (p.xy()-cellCenter(cell.x,cell.y))*.25f;
}

struct PavingRow {
    V3 left,center,rightEdge;
    V3 tangent;
    float s;

    V3 at(float fraction) const {
        return lerp(center,fraction<0 ? left : rightEdge,std::abs(fraction));
    }
};

PavingRow roadRow(const City& city,const Road& r,float s) {
    V3 tangent=r.tangent(s);
    V3 center=r.at(s);
    V3 left=r.surface(s,-r.halfWidth),edge=r.surface(s,r.halfWidth);
    if ((s==0 || s==r.length()) && !branch(city,r)) {
        const int node=s==0 ? r.a : r.b;
        // Weld the tiny chord-angle difference at the bridge crest and ends.
        for (int id:city.nodes[node].roads) {
            const Road& other=city.roads[id];
            if (&other==&r || branch(city,other)) continue;
            V3 entering=other.a==node ? other.tangent(0) : -other.tangent(other.length());
            entering*=s==0 ? -1.f : 1.f;
            if (dot(tangent,entering)<.999f) continue;
            tangent=unit(tangent+entering);
            V3 offset{right(unit(tangent.xy()))*r.halfWidth,0};
            left=center-offset;
            edge=center+offset;
            break;
        }
    }
    return {left,center,edge,tangent,s};
}

void pave(Geo g,const Cell& cell,const PavingRow& a,const PavingRow& b,std::span<const V3> seam) {
    const bool startTip=len2(a.rightEdge-a.left)<1e-8f;
    const bool endTip=len2(b.rightEdge-b.left)<1e-8f;
    if (startTip && endTip) return;
    auto row=[&](const PavingRow& r) {
        auto point=[&](V3 p,V3 across) {
            return g.vertex(p,cross(r.tangent,across),asphaltUV(cell,p),pavement);
        };
        if (len2(r.rightEdge-r.left)<1e-8f)
            return g.vertex(r.center,Up,asphaltUV(cell,r.center),pavement);
        auto index=point(r.left,r.center-r.left);
        point(r.center,r.rightEdge-r.left);
        point(r.rightEdge,r.rightEdge-r.center);
        return index;
    };
    const auto first=row(a),last=row(b);
    auto farCenter=endTip ? last : last+1;
    auto nearCenter=startTip ? first : first+1;
    auto anchor=endTip ? nearCenter : farCenter;
    auto prev=first;
    for (V3 p:seam) {
        auto next=g.vertex(p,Up,asphaltUV(cell,p),pavement);
        g.face(prev,next,anchor);
        prev=next;
    }
    g.face(prev,last,anchor);
    if (!startTip && !endTip) g.face(first,farCenter,nearCenter);
    if (!endTip) g.face(nearCenter,farCenter,last+2);
    if (!startTip) g.face(nearCenter,endTip ? last : last+2,first+2);
}

// Walk along the edge with the pavement on the left. The lip and channel
// share their endpoints at each curved return, including the dropped kerb.
void curb(Geo g,V3 a,V3 b,V3 outA,V3 outB,float hA,float hB,int detail) {
    if (detail==2 || len2(b-a)<.000001f) return;
    const Zone zone=zoneAt((a.xy()+b.xy())*.5f);
    Mat cap{0xa29e95,.62f};
    if (zone==Zone::Lantern) cap={0x706965,.64f};
    if (zone==Zone::WestQuay) cap=steel(0xaeb8bc,.44f);
    if (zone==Zone::Kiln) cap={0xd3a449,.55f};
    const V3 lipA=a+.35f*outA-Up*.02f, lipB=b+.35f*outB-Up*.02f;
    const V3 topA=lipA+Up*hA,topB=lipB+Up*hB;
    g.quad(a,b,lipB,lipA,{0x50535a,.44f});
    float bevel=detail ? 0.f : .02f;
    g.quad(lipA,lipB,topB-Up*bevel,topA-Up*bevel,{0x737478,.62f});
    if (!detail)
        g.quad(topA-Up*bevel,topB-Up*bevel,topB+outB*bevel,topA+outA*bevel,cap);
    g.quad(topA+outA*bevel,topB+outB*bevel,topB+outB*.21f,topA+outA*.21f,cap);
    g.quad(topA+outA*.21f,topB+outB*.21f,lipB+outB*.21f-Up*.3f,
           lipA+outA*.21f-Up*.3f,{0x555860,.67f});
}

void roadCurb(Geo g,const PavingRow& a,const PavingRow& b,float side,int detail) {
    V3 p=a.at(side),q=b.at(side);
    V3 u{unit((p-a.center).xy()),0},v{unit((q-b.center).xy()),0};
    if (side>0) curb(g,p,q,u,v,.15f,.15f,detail);
    else curb(g,q,p,v,u,.15f,.15f,detail);
    if (detail) return;
    // Saw cuts and recessed slotted drain covers in the gutter.
    float s=std::ceil(a.s/3.f)*3.f;
    for (;s<b.s;s+=3) {
        float t=(s-a.s)/(b.s-a.s);
        V3 out=unit(lerp(u,v,t)),along=unit(q-p);
        V3 base=lerp(p,q,t);
        Geo joint=g.local(Frame{base,along,out*side,Up});
        float y=side*.465f;
        joint.quad({-.012f,y-.085f,.133f},{.012f,y-.085f,.133f},
                   {.012f,y+.085f,.133f},{-.012f,y+.085f,.133f},{0x37393e,.7f});
        if (std::fmod(s,33.f)!=12.f) continue;
        Geo grate=g.local(Frame{base+.175f*out-Up*.004f,along,(out-Up*(.02f/.35f))*side,Up});
        grate.quad({-.33f,-.145f,0},{.33f,-.145f,0},{.33f,.145f,0},{-.33f,.145f,0},steel(0x51565c));
        for (int slot=-3;slot<=3;++slot) {
            float x=slot*.082f;
            grate.quad({x-.023f,-.109f,.003f},{x+.023f,-.109f,.003f},
                       {x+.023f,.109f,.003f},{x-.023f,.109f,.003f},{0x161a1c});
        }
    }
}

// The apron, turnout and motorway ramps all peel off to the right of a
// straight section. Only pave the part outside that section. At the seam,
// sample the rendered edge chord, including its changing crown.
float edgeHeight(const Road& r,float s,float side) {
    s=clamp(s,0,r.length());
    auto it=std::upper_bound(r.arc.begin()+1,r.arc.end()-1,s);
    float a=*(it-1),b=*it;
    return lerp(r.surface(a,side*r.halfWidth).z,r.surface(b,side*r.halfWidth).z,(s-a)/(b-a));
}

bool trimBranch(const City& city,const Road& r,PavingRow& a,PavingRow& b,std::vector<V3>& knots) {
    bool fromStart=!apron(city,r) && a.s+b.s<r.length();
    int node=fromStart ? r.a : r.b;
    if (r.kind==Street::Ramp && city.nodes[node].signal) return true;
    V2 intoBranch=outwardAxis(r,node);
    for (int id:city.nodes[node].roads) {
        const Road& through=city.roads[id];
        if (branch(city,through)) continue;
        V2 axis=outwardAxis(through,node);
        if (dot(axis,intoBranch)<.9f) continue;
        V2 out=right(axis)*(fromStart ? 1.f : -1.f);
        V2 start=city.nodes[node].p.xy();
        auto gap=[&](V3 p) {
            float d=dot(p.xy()-start,out)-through.halfWidth;
            return std::abs(d)<.00025f ? 0.f : d;
        };
        bool forward=through.a==node;
        float side=forward==fromStart ? 1.f : -1.f;
        auto station=[&](V3 p) {
            float d=dot(p.xy()-start,axis);
            return forward ? d : through.length()-d;
        };
        auto seam=[&](V3 p) {
            float d=dot(p.xy()-start,axis);
            return V3{start+axis*d+out*through.halfWidth,edgeHeight(through,station(p),side)};
        };
        if (apron(city,r)) {
            // Narrow the eight metre apron to the receiving lane at its tip.
            for (PavingRow* row:{&a,&b}) {
                float tip=smooth(10,0,r.length()-row->s);
                row->rightEdge=lerp(row->rightEdge,seam(row->rightEdge),tip);
            }
        }
        float ga=gap(a.rightEdge),gb=gap(b.rightEdge);
        if (ga<=0 && gb<=0) return false;
        float leftA=gap(a.left),leftB=gap(b.left);
        if (leftA>0 && leftB>0) break;
        V3 crossingPoint{};
        if (leftA*leftB<0)
            crossingPoint=seam(lerp(a.left,b.left,leftA/(leftA-leftB)));
        auto trim=[&](PavingRow& row,float left,float distance) {
            if (distance<=0) {
                V3 tip=seam(lerp(a.rightEdge,b.rightEdge,ga/(ga-gb)));
                row.left=row.center=row.rightEdge=tip;
            } else if (left<=0) {
                row.left=seam(lerp(row.left,row.rightEdge,-left/(distance-left)));
                row.center=lerp(row.left,row.rightEdge,.5f);
            }
        };
        trim(a,leftA,ga);
        trim(b,leftB,gb);
        // A single touching row needs the shared height but has no shared run.
        if ((leftA==0 && leftB>0) || (leftB==0 && leftA>0)) break;
        // The left edge can enter or leave the mainline between two rows.
        // Preserve that corner and each mainline vertex in the shared run.
        if (leftA>0) knots.push_back(crossingPoint);
        float s=station(leftA>0 ? crossingPoint : a.left);
        float t=station(leftB>0 ? crossingPoint : b.left);
        auto begin=std::upper_bound(through.arc.begin(),through.arc.end(),std::min(s,t)+.0005f);
        auto first=knots.size();
        for (auto it=begin;it!=through.arc.end() && *it<std::max(s,t)-.0005f;++it)
            knots.push_back(through.surface(*it,side*through.halfWidth));
        if (t<s) std::reverse(knots.begin()+first,knots.end());
        if (leftB>0) knots.push_back(crossingPoint);
        break;
    }
    return true;
}

// Use the same diagonal as pave(). Bilinear interpolation cuts through
// the triangle on one side of a changing crown and floats on the other.
V3 stripPoint(const PavingRow& a,const PavingRow& b,float s,float u) {
    float t=(s-a.s)/(b.s-a.s);
    float left=u<0 ? -1.f : 0.f;
    float across=u-left;
    V3 start=a.at(left),end=b.at(left+1);
    if (across<t) return start+(b.at(left)-start)*t+(end-b.at(left))*across;
    return start+(a.at(left+1)-start)*across+(end-a.at(left+1))*t;
}

void stripe(Geo g,const PavingRow& a,const PavingRow& b,float start,float end,
            float left,float edge,Mat m) {
    start=std::max(start,a.s);
    end=std::min(end,b.s);
    if (end-start<.0005f) return;
    auto corner=[&](float s,float u) {
        return stripPoint(a,b,s,u)+Up*paintLift;
    };
    auto panel=[&](float from,float to) {
        V3 p=corner(from,left),q=corner(to,left),u=corner(to,edge),v=corner(from,edge);
        g.quad(p,q,u,v,m,{(to-from)*.5f,len(v-p)*.5f});
    };
    float u=(left+edge)*.5f;
    float split=lerp(a.s,b.s,u<0 ? u+1 : u);
    float side=u<0 ? -1.f : 1.f;
    float twist=(b.at(side)-b.center).z-(a.at(side)-a.center).z;
    if (std::abs(twist)>.01f && split>start+.002f && split<end-.002f) {
        panel(start,split);
        panel(split,end);
    } else panel(start,end);
}

void catEye(Geo g,V3 p,V3 tangent,RGB color) {
    Geo stud=g.local(p,heading(tangent.xy()),std::asin(clamp(tangent.z,-1,1)));
    constexpr Mat base{0x494a48,.46f,.35f};
    Mat lens=lit(color,.65f);
    for (float sign:{-1.f,1.f}) {
        float x=sign*.078f,y=sign*.052f;
        stud.quad({x,-y,.006f},{x,y,.006f},{x*.46f,y,.034f},{x*.46f,-y,.034f},lens);
    }
    stud.quad({-.036f,-.052f,.034f},{.036f,-.052f,.034f},
              {.036f,.052f,.034f},{-.036f,.052f,.034f},base);
}

bool forkAlong(const City& city,const Road& r,int node) {
    for (int id:city.nodes[node].roads) {
        const Road& other=city.roads[id];
        if (other.oneWay && dot(outwardAxis(r,node),outwardAxis(other,node))>.9f) return true;
    }
    return false;
}

void longitudinal(Geo g,const City& city,const Road& r,const PavingRow& a,const PavingRow& b,
                  float start,float end,int detail) {
    const float w=r.halfWidth;
    const bool express=r.kind==Street::Express;
    const bool garage=apron(city,r);
    const bool bay=r.oneWay && r.deck==Deck::Ground;
    const bool bridge=r.deck==Deck::HighBridge || r.deck==Deck::LowBridge;
    float lo=start>0 ? start+.4f : 0;
    float hi=r.length()-(end>0 ? end+.4f : 0);
    if (bridge) {
        lo=.1f;
        hi=r.length()-.1f;
        for (float side:{-1.f,1.f}) {
            float u=side<0 ? -1.f : 0.f;
            for (float joint:{0.f,hi}) {
                stripe(g,a,b,joint,joint+.07f,u,u+1,steel(0x272d32));
                stripe(g,a,b,joint+.07f,joint+.1f,u,u+1,steel(0x84898c));
            }
        }
    }
    auto line=[&](float u,Mat m,float width=.15f) {
        stripe(g,a,b,lo,hi,(u-width*.5f)/w,(u+width*.5f)/w,m);
    };
    auto dashes=[&](float u,float on,float period) {
        for (float s=std::floor(a.s/period)*period;s<b.s;s+=period)
            stripe(g,a,b,std::max(lo,s),std::min(hi,s+on),(u-.075f)/w,(u+.075f)/w,whiteLine);
    };
    if (!branch(city,r)) {
        if (express || r.kind==Street::Avenue) {
            const float inset=express ? 1.8f : 1.6f;
            for (float side:{-1.f,1.f}) {
                line(side*inset,amberLine);
                dashes(side*.5f*(r.laneOffset(0)+r.laneOffset(1)),3.05f,dashPeriod);
            }
        } else line(0,amberLine);
    }

    const float mid=(a.s+b.s)*.5f;
    const bool fork=(express || r.kind==Street::Ridge) &&
        ((mid<76 && forkAlong(city,r,r.a)) || (r.length()-mid<76 && forkAlong(city,r,r.b)));
    for (float side:{-1.f,1.f}) {
        if (r.kind==Street::Local && !garage && !bay) continue;
        if (r.kind==Street::Ramp &&
            std::min(len2(a.rightEdge-a.left),len2(b.rightEdge-b.left))<4*w*w-.1f) continue;
        if (bay && (side<0 || std::min(mid,r.length()-mid)<18)) continue;
        if (garage && mid>32) continue;
        float edge=side*(w-(express ? 2.f : r.kind==Street::Ramp ? 1.6f : garage ? .37f : .22f));
        if (fork && (express || side>0)) dashes(edge,.91f,3.65f);
        else line(edge,side<0 && r.kind==Street::Ramp ? amberLine : whiteLine);
    }
    if (detail || branch(city,r)) return;
    float s=std::ceil((a.s-5)/dashPeriod)*dashPeriod+5;
    if (s>=b.s || s<lo || s>hi) return;
    auto reflect=[&](float u,RGB color) {
        catEye(g,stripPoint(a,b,s,u/w),r.tangent(s),color);
    };
    if (r.lanes>1) {
        for (float side:{-1.f,1.f}) reflect(side*.5f*(r.laneOffset(0)+r.laneOffset(1)),0xe9f5fb);
    } else reflect(0,0xffb44e);
}

// A tapered shaft and swept head, facing the legal direction of travel.
void arrow(Geo g,const Road& r,float s,float sign,float offset) {
    V3 p=r.surface(s,offset)+Up*.014f;
    V3 front=r.tangent(s)*sign;
    V3 across=unit(r.surface(s,offset+.2f)-r.surface(s,offset-.2f))*sign;
    Geo mark=g.local(Frame{p,front,across,Up});
    mark.quad({-2.2f,-.15f,0},{.58f,-.15f,0},{.58f,.15f,0},{-2.2f,.15f,0},whiteLine);
    mark.quad({.58f,-.15f,0},{.20f,-.74f,0},{2.2f,0,0},{.58f,.15f,0},whiteLine);
    mark.tri({.58f,.15f,0},{2.2f,0,0},{.2f,.74f,0},whiteLine);
}

void approachPaint(Geo g,const City& city,const Road& r,const PavingRow& a,
                   const PavingRow& b,float distance,bool forward) {
    if (r.oneWay && !forward) return;
    int node=forward ? r.b : r.a;
    const Junction& j=city.nodes[node];
    if (!distance || j.roads.size()<3) return;
    float sign=forward ? 1.f : -1.f;
    float bar=forward ? r.length()-distance : distance;
    if (j.signal || r.kind!=Street::Avenue) {
        float inner=r.oneWay ? 0.f : r.lanes>1 ? .2f : .04f;
        float lo=forward ? bar-.4f : bar;
        stripe(g,a,b,lo,lo+.4f,forward ? inner : -.96f,forward ? .96f : -inner,whiteLine);
        if (r.oneWay) stripe(g,a,b,lo,lo+.4f,-.96f,0,whiteLine);
    }
    float s=bar-sign*14;
    if (s<a.s || s>=b.s || (!j.signal && r.kind!=Street::Ramp)) return;
    V2 headingIn=-outwardAxis(r,node);
    for (int id:j.roads) {
        const Road& other=city.roads[id];
        if (other.oneWay && other.a!=node) continue;
        if (dot(headingIn,outwardAxis(other,node))>.85f) {
            for (int i=0;i<r.lanes;++i) arrow(g,r,s,sign,sign*r.laneOffset(i));
            break;
        }
    }
}

// Clip the asphalt triangle to each white rectangle in the arm's local frame.
// Keeping Z in the interpolation lets a crossing run over a ramp landing.
void crossing(Geo g,V3 origin,V3 p,V3 q,V2 axis,float width,float outer) {
    const V2 lateral=right(axis);
    auto local=[&](V3 v) {
        V3 d=v-origin;
        return V3{dot(d.xy(),axis),dot(d.xy(),lateral),d.z};
    };
    V3 a=local(p),b=local(q);
    float inner=outer-2.4f;
    if (std::max(a.x,b.x)<=inner) return;
    const int bars=int((2*width-.25f)/.87f);
    Geo ink=g.local(Frame{origin+Up*paintLift,{axis,0},{lateral,0},Up});
    for (int i=0;i<bars;++i) {
        float y=(i-.5f*(bars-1))*.87f;
        if (y+.24f<=std::min({0.f,a.y,b.y}) || y-.24f>=std::max({0.f,a.y,b.y})) continue;
        std::array<V3,8> poly{{{},a,b}},next{};
        int n=3;
        auto clip=[&](V2 normal,float limit) {
            if (!n) return;
            int count=0;
            V3 last=poly[n-1];
            float before=dot(last.xy(),normal)-limit;
            for (int k=0;k<n;++k) {
                V3 current=poly[k];
                float now=dot(current.xy(),normal)-limit;
                if (now*before<0) next[count++]=lerp(last,current,before/(before-now));
                if (now>=0) next[count++]=current;
                last=current;
                before=now;
            }
            poly=next;
            n=count;
        };
        clip({1,0},inner);
        clip({-1,0},-outer);
        clip({0,1},y-.24f);
        clip({0,-1},-y-.24f);
        for (int k=2;k<n;++k)
            ink.tri(poly[0],poly[k-1],poly[k],whiteLine);
    }
}

// Follow the exposed perimeter from one mouth to the next. A T has a
// straight back edge. An outside bend wraps around the node instead of
// cutting diagonally across the turning lane.
template<class Emit>
void returnCurve(V3 center,V3 p,V3 q,V2 from,V2 to,int detail,Emit emit) {
    V3 u{right(from),0},v{-right(to),0};
    float angle=cross(from,to);
    if (std::abs(angle)<.05f) {
        // Keep the wider arm intact up to the node. Only the narrower
        // approach takes the taper along the back of a T.
        float a=dot(p-center,u),b=dot(q-center,v);
        if (dot(from,to)<0 && std::abs(a-b)>.001f) {
            V3 normal=a>b ? u : v;
            V3 mid=center+normal*std::max(a,b);
            emit(p,mid,u,normal,.15f,.15f);
            emit(mid,q,normal,v,.15f,.15f);
            return;
        }
        emit(p,q,u,v,.15f,.15f);
        return;
    }
    if (angle<0) {
        V3 first=p-V3{from*dot((p-center).xy(),from),0};
        V3 last=q-V3{to*dot((q-center).xy(),to),0};
        emit(p,first,u,u,.15f,.15f);
        emit(last,q,v,v,.15f,.15f);
        p=first;
        q=last;
    }
    // Tangent-matched quarter ellipse, including differences in arm width.
    float x=cross((p-q).xy(),to)/angle;
    float y=cross(from,(q-p).xy())/angle;
    V3 c1=p-V3{from,0}*(.552285f*x);
    V3 c2=q-V3{to,0}*(.552285f*y);
    V3 prev=p,normal=u;
    float h=.15f;
    int steps=detail==2 ? 3 : detail ? 6 : 12;
    for (int i=1;i<=steps;++i) {
        float t=float(i)/steps;
        V3 a=lerp(lerp(p,c1,t),lerp(c1,c2,t),t);
        V3 b=lerp(lerp(c1,c2,t),lerp(c2,q,t),t);
        V3 next=i==steps ? q : lerp(a,b,t);
        V3 n=i==steps ? v : V3{-right(unit((b-a).xy())),0};
        float drop=smooth(.48f,.19f,std::abs(t-.5f));
        float height=.15f-.125f*drop;
        emit(prev,next,normal,n,h,height);
        prev=next;
        normal=n;
        h=height;
    }
}

void intersection(Geo g,const City& city,const Cell& cell,int node,int detail) {
    float distance=mouth(city,node);
    if (!distance) return;
    const Junction& j=city.nodes[node];
    auto arms=j.roads;
    std::sort(arms.begin(),arms.end(),[&](int a,int b) {
        return heading(outwardAxis(city.roads[a],node))<heading(outwardAxis(city.roads[b],node));
    });
    auto row=[&](const Road& r) {
        float d=cut(r,distance);
        auto result=roadRow(city,r,node==r.a ? d : r.length()-d);
        if (node==r.b) std::swap(result.left,result.rightEdge);
        return result;
    };
    auto point=[&](V3 p) {return g.vertex(p,Up,asphaltUV(cell,p),pavement);};
    auto center=point(j.p);
    auto wedge=[&](V3 p,V3 q) {
        if (cross((p-j.p).xy(),(q-j.p).xy())<.000001f) return;
        auto i=point(p);
        g.face(center,i,point(q));
        if (detail==2 || arms.size()<3) return;
        for (int id:arms) {
            const Road& r=city.roads[id];
            crossing(g,j.p,p,q,outwardAxis(r,node),r.halfWidth,distance-2);
        }
    };
    for (size_t i=0;i<arms.size();++i) {
        const Road& r=city.roads[arms[i]];
        const Road& next=city.roads[arms[(i+1)%arms.size()]];
        auto a=row(r),b=row(next);
        wedge(a.left,a.center);
        wedge(a.center,a.rightEdge);
        returnCurve(j.p,a.rightEdge,b.left,outwardAxis(r,node),outwardAxis(next,node),detail,
            [&](V3 p,V3 q,V3 outP,V3 outQ,float hP,float hQ) {
                wedge(p,q);
                curb(g,q,p,outQ,outP,hQ,hP,detail);
            });
    }
}

void spanGeometry(Geo g,const City& city,const Cell& cell,Span span,int detail) {
    const Road& r=city.roads[span.road];
    int i=span.segment;
    float start=junctionSetback(city,r,r.a),end=junctionSetback(city,r,r.b);
    float lo=std::max(start,r.arc[i]),hi=std::min(r.length()-end,r.arc[i+1]);
    if (hi<=lo) return;
    PavingRow a=roadRow(city,r,lo),b=roadRow(city,r,hi);
    std::vector<V3> knots;
    if (branch(city,r) && !trimBranch(city,r,a,b,knots)) return;
    pave(g,cell,a,b,knots);
    if (detail==2) return;
    longitudinal(g,city,r,a,b,start,end,detail);
    if (lo<start+17) approachPaint(g,city,r,a,b,start,false);
    if (hi>r.length()-end-17) approachPaint(g,city,r,a,b,end,true);
    if (apron(city,r)) {
        if (lo<=17 && hi>17) arrow(g,r,17,1,0);
        if (hi<=32) {
            roadCurb(g,a,b,-1,detail);
            roadCurb(g,a,b,1,detail);
        }
    } else if (r.deck==Deck::Ground && r.kind!=Street::Ridge && !r.oneWay) {
        for (float side:{-1.f,1.f}) {
            if (side>0 && city.garage.road>=0 &&
                r.b==city.roads[city.garage.road].b && hi>r.length()-34) continue;
            roadCurb(g,a,b,side,detail);
        }
    }
}

} // namespace

void roadGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    Geo g{out.mesh};
    for (Span span:cell.spans) spanGeometry(g,city,cell,span,detail);
    for (int node:cell.junctions) intersection(g,city,cell,node,detail);
}

} // namespace night

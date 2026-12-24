#include "NSMesh.h"

namespace night {
namespace {
// Four panels to the 38 m viaduct pitch. Every panel starts on an exact
// station, independent of tessellation, cell boundaries and viewing distance.
constexpr float pitch=9.5f;
constexpr float seat=13.5f;
constexpr Mat iron=steel(0x384753,.48f);
constexpr Mat rib{0xc14632,.46f,.41f,.63f,Surface::Metal};
constexpr Mat tendon{0xffc69a,.36f,.43f,.77f};
constexpr Mat ember=lit(0xff693b,3.6f);
constexpr Mat pearl{0xc4e0d4,.36f,.41f,.57f,Surface::Metal};
constexpr Mat jade{0x297773,.43f,.52f,.44f,Surface::Metal};
constexpr Mat mint=lit(0x85ffdf,3.1f);

// Local +Y points outboard and +X follows traffic. Keep the shoes level
// across their width but pick up the actual pavement bank at each rail.
Frame edge(const Road& r,float s,float side) {
    V2 forward=unit(r.tangent(s).xy())*side;
    return {r.surface(s,side*r.halfWidth),V3{forward,0},V3{right(forward),0},Up};
}

// Join successive rings of a folded box section without internal end caps.
std::array<V3,4> ring(V3 p,V3 x,V3 y) {
    return {p-x-y,p+x-y,p+x+y,p-x+y};
}

void shell(Geo g,const std::array<V3,4>& a,const std::array<V3,4>& b,
           Mat bottom,Mat sides,Mat top) {
    g.quad(a[0],a[1],b[1],b[0],bottom);
    g.quad(a[1],a[2],b[2],b[1],sides);
    g.quad(a[2],a[3],b[3],b[2],top);
    g.quad(a[3],a[0],b[0],b[3],sides);
}

// The tie carries the hanger sockets and closes the thrust between feet.
// Its inner flange laps the deck lip, outside the barrier and above the soffit.
void tie(Geo g,Frame a,Frame b,float side,bool large,int detail,bool first,bool last) {
    auto section=[&](Frame f) {
        return ring(f.point({0,2,large ? .47f : .31f}),f.y*(side*1.52f),Up*(large ? .58f : .42f));
    };
    const auto p=section(a),q=section(b);
    if (detail==2) {
        if (side>0) g.quad(p[1],p[2],q[2],q[1],rib);
        else g.quad(p[3],p[0],q[0],q[3],rib);
        g.quad(p[2],p[3],q[3],q[2],iron);
    } else {
        shell(g,p,q,iron,rib,iron);
        if (first) g.quad(p[3],p[2],p[1],p[0],iron);
        if (last) g.quad(q[0],q[1],q[2],q[3],iron);
    }
}

void sounding(Geo g,const Road& r,float s,int count,int i,float rise,int detail) {
    const bool large=count>8;
    // Basket-handle ribs converge high above the lamps. The four low
    // bowstrings stay below the west skycar and have no overhead members.
    auto bow=[&](int j) {
        const float t=2.f*j/count-1;
        return 1-t*t;
    };
    auto axis=[&](Frame f,int j) {
        const float u=bow(j);
        const float lean=large ? 6.2f*u*u : 0;
        return f.point({0,seat-r.halfWidth-lean,(large ? 1.9f : .87f)+rise*u});
    };
    auto section=[&](Frame f,int j,float side) {
        float width=large ? 1.16f-.34f*bow(j) : .48f;
        float depth=large ? 1.57f-.51f*bow(j) : .56f;
        return ring(axis(f,j),f.y*(side*width),Up*depth);
    };
    for (float side:{-1.f,1.f}) {
        const Frame a=edge(r,s,side);
        const V3 head=axis(a,i);
        if (i<count) {
            const Frame b=edge(r,s+pitch,side);
            tie(g,a,b,side,large,detail,i==0,i+1==count);
            const auto p=section(a,i,side),q=section(b,i+1,side);
            shell(g,p,q,ember,rib,rib);
            if (detail<2) {
                // Raised cover plates follow the lower flange on both faces.
                for (int k:{0,1}) {
                    V3 lift=Up*(large ? .29f : .14f);
                    g.beam(p[k]+lift,q[k]+lift,large ? .16f : .09f,large ? .38f : .16f,ember);
                }
            }
        }
        if (i==0 || i==count) {
            Geo shoe=g.local(a);
            const float y=seat-r.halfWidth;
            shoe.box({0,y,large ? 1.27f : .66f},large ? V3{5.4f,3,2.74f} : V3{2.8f,2.4f,1.48f},iron);
            // The end diaphragm hides the open cut of the inclined rib.
            shoe.box({0,y,large ? 2.84f : 1.23f},large ? V3{2.8f,2.65f,1.42f} : V3{1.5f,1.44f,.47f},rib);
            if (!detail) {
                const float z=large ? 1.52f : .76f;
                shoe.tube({0,y-1.62f,z},{0,y+1.62f,z},large ? .76f : .43f,steel(0xa19685),12);
                for (float sign:{-1.f,1.f})
                    shoe.box({sign*(large ? 2.3f : 1.14f),y,z},{.19f,large ? 3.04f : 2.44f,z},ember);
            }
            continue;
        }
        if (large && i==count/2)
            g.tube(head+Up,head+Up*1.69f,.34f,lit(0xff3524,7),detail ? 4 : 8);
        if (detail==2 && i%2) continue;
        const V3 foot=a.point({0,seat-r.halfWidth,large ? .94f : .62f});
        const V3 cable=unit(head-foot);
        const float radius=large ? .145f : .096f;
        g.tube(foot,head,detail==2 ? radius*1.45f : radius,tendon,detail ? 4 : 6,false);
        if (detail==2) continue;
        const float h=large ? 1.92f : .88f;
        g.cone(foot,foot+cable*h,2.8f*radius,1.4f*radius,iron,6,false);
        if (!detail) {
            g.tube(foot+cable*(h*.64f),foot+cable*(h*.76f),radius*2.02f,lit(0xffb360,2.6f),6,false);
            g.cone(head-cable*(h*1.37f),head,radius,3*radius,iron,6,false);
        }
    }
    if (!large || i<4 || i>24 || i%2) return;
    // Open zigzag wind bracing between the two inclined arches.
    V3 left=axis(edge(r,s,-1),i),rightHead=axis(edge(r,s,1),i);
    if (i==4 || i==24 || i==14) g.beam(left,rightHead,.86f,1.08f,rib);
    if (i<24) {
        const float side=(i/2)%2 ? -1.f : 1.f;
        g.beam(side<0 ? left : rightHead,axis(edge(r,s+2*pitch,-side),i+2),.69f,.82f,rib);
    }
}

// Crown's baffles fold into cantilevered sunshades. The open median slit
// widens at the ends of each gallery so the skyline returns between groups.
void gallery(Geo g,const Road& r,float s,int offset,int panels,int detail) {
    const float t=1-std::abs(float(offset)/panels);
    const float height=16.5f+10.5f*t;
    for (float side:{-1.f,1.f}) {
        Geo fin=g.local(edge(r,s,side));
        const float y=seat-r.halfWidth;
        const auto base=detail==2 ? ring({0,2,-.08f},{1.29f,0,0},{0,1.52f,0})
                                  : ring({0,y,.36f},{1.29f,0,0},{0,.59f,0});
        const auto elbow=ring({1.7f,y+1.85f,height*.69f},{2.1f,0,0},{0,.54f,.32f});
        const auto tip=ring({3.5f,-3.8f-4.7f*t,height},{1.26f,0,0},{0,.13f,.23f});
        if (detail!=2) fin.box({0,2,.32f},{3.15f,3.04f,.86f},iron);
        const Mat seam=detail==2 ? lit(0x64ccb2,1.08f) : jade;
        shell(fin,base,elbow,pearl,seam,jade);
        shell(fin,elbow,tip,pearl,seam,pearl);
        fin.quad(tip[0],tip[1],tip[2],tip[3],mint);
        if (detail==2) continue;
        // Lit seams face both approaches. The shade remains open between fins.
        for (int k:{0,1}) {
            fin.beam(base[k],elbow[k],.18f,.22f,mint);
            fin.beam(elbow[k],tip[k],.21f,.22f,mint);
        }
        if (detail) continue;
        fin.box({0,y,.96f},{2.94f,1.54f,.48f},jade);
        for (float x:{-1.12f,1.12f})
            fin.tube({x,y-.91f,.97f},{x,y+.91f,.97f},.15f,steel(0xc2ab84),6);
        for (float u:{.18f,.36f,.54f,.72f}) {
            V3 a=lerp(elbow[0],tip[0],u),b=lerp(elbow[1],tip[1],u);
            fin.beam(a,b,.17f,.21f,iron);
        }
    }
}
} // namespace

void spanGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    if (out.mesh.layout) return;
    Geo g{out.mesh};
    for (Span span:cell.spans) {
        const Road& r=city.roads[span.road];
        if (r.deck!=Deck::Viaduct) continue;
        const float a=r.arc[span.segment],b=r.arc[span.segment+1];
        // The segment containing a station owns its entire panel, including
        // the joint at the start. Neighbors use identical full-detail rings.
        for (float s=std::ceil(a/pitch)*pitch;s<b;s+=pitch) {
            if (r.sounding()) {
                if (s>=Road::archStart && s<=Road::archEnd) sounding(g,r,s,28,int((s-Road::archStart)/pitch),50,detail);
                for (float center:{551.f,779.f,1691.f,1881.f}) {
                    // At the second crossing the taxi envelope starts at Z102.3.
                    if (std::abs(s-center)<=38)
                        sounding(g,r,s,8,int((s-center+38)/pitch),center==779 ? 5.f : 6.4f,detail);
                }
            } else if (r.gallery()) {
                for (float center:{57.f,627.f,1615.f}) {
                    const int panels=center==1615 ? 8 : 5;
                    const int offset=int((s-center)/pitch);
                    if (std::abs(offset)<=panels) gallery(g,r,s,offset,panels,detail);
                }
            }
        }
    }
}
} // namespace night

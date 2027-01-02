#include "NSShipFittings.h"

namespace night::ship {
namespace {

// Whatever is fixed to a wall or lies on a deck, with X along its normal and Z up the wall.
Frame on(V3 p,V3 out) {
    const V3 x=unit(out),y=unit(cross(Up,x),V3{0,1,0});
    return {p,x,y,cross(x,y)};
}
int round(int detail,int sides) {return detail==0 ? sides : detail==1 ? std::max(4,sides/2) : 3;}

} // namespace

V3 Line::operator()(float u) const {
    const int n=int(knots.size())-1;
    const float s=sat(u)*float(n);
    const int i=std::min(int(s),n-1);
    const float t=s-float(i);
    const auto step=[&](int k) {return knots[std::size_t(k)+1]-knots[std::size_t(k)];};
    const auto soft=[](float a,float b) {return a*b<=0 ? 0.f : 2*a*b/(a+b);};
    const auto slope=[&](int k) {
        if (k==0) return step(0);
        if (k==n) return step(n-1);
        const V3 a=step(k-1),b=step(k);
        return V3{soft(a.x,b.x),soft(a.y,b.y),soft(a.z,b.z)};
    };
    return lerp(knots[std::size_t(i)],knots[std::size_t(i)+1],t*t*(3-2*t))+(slope(i)*(1-t)-slope(i+1)*t)*(t*(1-t));
}

V3 Lines::point(float u,float t) const {
    if (t<=1) return lerp(keel(u),chine(u),std::max(0.f,t));
    const float v=std::min(1.f,t-1);
    V3 p=lerp(chine(u),rail(u),v);
    const float bow=smooth(.5f,.86f,u)*(1-smooth(.9f,1,u));
    p.y=std::max(0.f,p.y+4*v*(1-v)*(belly*(1-smooth(.45f,.75f,u))-flare*bow));
    return p;
}

float Lines::level(float u,float z) const {
    float low=0,high=2;
    if (z<=point(u,0).z) return 0;
    if (z>=point(u,2).z) return 2;
    for (int i=0;i<18;++i) {
        const float mid=.5f*(low+high);
        (point(u,mid).z<z ? low : high)=mid;
    }
    return .5f*(low+high);
}

float Lines::station(float x,float z) const {
    float low=0,high=1;
    for (int i=0;i<18;++i) {
        const float mid=.5f*(low+high);
        (point(mid,level(mid,z)).x<x ? low : high)=mid;
    }
    return .5f*(low+high);
}

void shell(Geo half,const Lines& h,std::initializer_list<Coat> coats,int nu,int nv) {
    float from=-99;
    for (const Coat& coat:coats) {
        for (int part=0;part<2;++part) {
            const auto cut=[&](float u,float z) {return clamp(h.level(u,z),float(part),float(part+1));};
            float most=0;
            for (int i=0;i<=nu;++i) most=std::max(most,cut(float(i)/float(nu),coat.top)-cut(float(i)/float(nu),from));
            if (most<1.e-3f) continue;
            const int rows=std::max(1,int(std::ceil(most*float(nv))));
            const auto edge=[&](float u,float v) {return h.point(u,lerp(cut(u,from),cut(u,coat.top),v));};
            loft(half,coat.m,nu,rows,edge);
            for (float u:{0.f,1.f}) {
                if (edge(u,0).y+edge(u,1).y<.002f) continue;
                loft(half,coat.m,1,rows,[&](float s,float v) {const V3 p=edge(u,v); return V3{p.x,p.y*(u>0 ? 1-s : s),p.z};});
            }
        }
        from=coat.top;
    }
}

void stern(Geo half,const Lines& h,float u,float level,float inset,Mat cap,Mat inner) {
    const V3 tail=h.rail(0),rim=h.rail(u);
    half.quad({tail.x,0,tail.z},{rim.x,0,rim.z},rim,tail,cap);
    half.quad({rim.x,0,level},h.inside(rim,level,inset),h.inside(rim,rim.z,inset),{rim.x,0,rim.z},inner);
}

void decal(Geo half,const Lines& h,Mat m,V2 a,V2 b,V2 c,V2 d,int nu,int nv,float lift) {
    loft(half,m,nu,nv,[&](float u,float v) {
        const V2 q=lerp(lerp(a,b,u),lerp(d,c,u),v);
        return h.side(q.x,q.y)+V3{0,lift,0};
    });
}

void fender(Geo half,const Lines& h,float u0,float u1,float below,float radius,Mat m,int nu,int around) {
    const auto at=[&](float u,float v) {
        const float s=lerp(u0,u1,u);
        const V2 along=unit((h.rail(std::min(1.f,s+.01f))-h.rail(std::max(0.f,s-.01f))).xy(),V2{1,0});
        const float a=lerp(-.62f*Pi,.62f*Pi,v);
        V3 p=h.rail(s)-Up*below+V3{right(along)*(radius*std::cos(a)),radius*std::sin(a)};
        if (s>.999f && along.y<-.1f) p+=V3{along*(-p.y/along.y),0}; // Mitred, so that both sides meet over the stem.
        return p;
    };
    loft(half,m,nu,around,at);
    // Its ends.
    for (float u:{0.f,1.f}) if (u*u1<.999f) loft(half,m,1,around,[&](float s,float v) {
        const V3 p=at(u,v),q=at(u,1-v);
        return lerp(p,(p+q)*.5f,u>0 ? s : 1-s);
    });
}

void nameHull(Geo g,const Lines& h,float x,float z,std::string_view name,float height,Mat m,float lift) {
    const float u=h.station(x,z);
    for (bool port:{false,true}) lettering(g,[&](float t,float v) {return h.point(t,2*v);},u,.5f*h.level(u,z),name,height,m,.58f,port,lift);
}

void extrude(Geo g,std::initializer_list<V2> profile,float y0,float y1,Mat m) {
    std::vector<V2> p(profile);
    float area=0;
    for (std::size_t i=0;i<p.size();++i) area+=cross(p[i],p[(i+1)%p.size()]);
    if (area>0) std::reverse(p.begin(),p.end());
    const auto at=[](V2 q,float y) {return V3{q.x,y,q.y};};
    for (std::size_t i=0;i<p.size();++i) {
        const V2 a=p[i],b=p[(i+1)%p.size()];
        g.quad(at(a,y0),at(b,y0),at(b,y1),at(a,y1),m);
        if (i<1 || i+1>=p.size()) continue;
        g.tri(at(p[0],y1),at(a,y1),at(b,y1),m);
        g.tri(at(p[0],y0),at(b,y0),at(a,y0),m);
    }
}

void prism(Geo half,std::span<const V3> foot,std::span<const V3> eave,Mat side,Mat top,Mat under) {
    const std::size_t n=foot.size();
    for (std::size_t i=0;i+1<n;++i) if (foot[i].y+foot[i+1].y>0) half.quad(foot[i],foot[i+1],eave[i+1],eave[i],side);
    // From the middle line, so that a plan may narrow and widen again.
    const auto lid=[&](std::span<const V3> p,bool up,Mat m) {
        for (std::size_t i=0;i+1<n;++i) {
            const V3 a{p[i].x,0,p[i].z},b{p[i+1].x,0,p[i+1].z};
            if (std::abs(a.x-b.x)<1.e-4f) continue; // An end that stands square has no share of the lid.
            if (up) half.quad(a,p[i],p[i+1],b,m);
            else half.quad(b,p[i+1],p[i],a,m);
        }
    };
    lid(eave,true,top);
    lid(foot,false,under);
}

void slab(Geo half,std::span<const V3> plan,float thick,Mat side,Mat top,Mat under) {
    std::vector<V3> high(plan.begin(),plan.end());
    for (V3& p:high) p.z+=thick;
    prism(half,plan,high,side,top,under);
}

void block(Geo g,V3 center,V3 size,float bevel,Mat m) {
    const float x=.5f*size.x,y=.5f*size.y,b=std::min({bevel,.45f*size.x,.45f*size.y,.9f*size.z}),low=center.z-.5f*size.z,high=low+size.z;
    const auto ring=[&](float z,float in) {
        const float u=x-in,v=y-in,c=b*.6f;
        std::array<V3,8> r{V3{u,-v+c,z},{u,v-c,z},{u-c,v,z},{-u+c,v,z},{-u,v-c,z},{-u,-v+c,z},{-u+c,-v,z},{u-c,-v,z}};
        for (V3& p:r) p+=V3{center.x,center.y,0};
        return r;
    };
    const std::array rings{ring(low,0),ring(high-b,0),ring(high,b)};
    for (std::size_t k=0;k<2;++k) for (std::size_t i=0;i<8;++i) g.quad(rings[k][i],rings[k][(i+1)%8],rings[k+1][(i+1)%8],rings[k+1][i],m);
    for (std::size_t i=1;i<7;++i) {
        g.tri(rings[2][0],rings[2][i],rings[2][i+1],m);
        g.tri(rings[0][0],rings[0][i+1],rings[0][i],m);
    }
}

void bore(Geo g,V3 a,V3 b,float r0,float r1,Mat m,int sides) {
    const V3 x=unit(b-a),y=unit(cross(std::abs(x.z)>.9f ? V3{1,0,0} : Up,x)),z=cross(x,y);
    const auto at=[&](V3 c,float r,int i) {const V2 d=dir(Tau*float(i)/float(sides)); return c+y*(r*d.x)+z*(r*d.y);};
    for (int i=0;i<sides;++i) g.quad(at(b,r1,i),at(b,r1,i+1),at(a,r0,i+1),at(a,r0,i),m);
}

void wall(Geo g,const Wall& w,std::span<const V2> panes,V2 row,Mat skin,Mat inside,int detail,float thick,Mat pane) {
    const V3 n=unit(cross(w.b-w.a,w.d-w.a));
    const float wide=std::max(.01f,.5f*(len(w.b-w.a)+len(w.c-w.d))),high=std::max(.01f,.5f*(len(w.d-w.a)+len(w.c-w.b)));
    // The two halves of a full-width windscreen meet on the centreline, even at the inner lip.
    const bool continuous=!panes.empty() && panes.front().x==0 && w.a.y==0 && w.d.y==0;
    const auto at=[&](float s,float t,float deep=0) {
        V3 p=lerp(lerp(w.a,w.b,s),lerp(w.d,w.c,s),t)-n*deep;
        if (continuous && s==0) p.y=0;
        return p;
    };
    const auto piece=[&](V2 s,V2 t) {
        if (s.y-s.x<1.e-4f || t.y-t.x<1.e-4f) return;
        g.quad(at(s.x,t.x),at(s.y,t.x),at(s.y,t.y),at(s.x,t.y),skin);
        if (!detail) g.quad(at(s.x,t.y,thick),at(s.y,t.y,thick),at(s.y,t.x,thick),at(s.x,t.x,thick),inside);
    };
    if (panes.empty()) return piece({0,1},{0,1});
    piece({0,1},{0,row.x});
    piece({0,1},{row.y,1});
    if (detail>1) {
        const float from=panes.front().x,to=panes.back().y;
        piece({0,from},row);
        piece({to,1},row);
        g.quad(at(from,row.x),at(to,row.x),at(to,row.y),at(from,row.y),pane);
        return;
    }
    float last=0;
    for (const V2& s:panes) {
        piece({last,s.x},row);
        last=s.y;
        if (detail) {
            g.quad(at(s.x,row.x),at(s.y,row.x),at(s.y,row.y),at(s.x,row.y),pane);
            continue;
        }
        // The reveal, a black gasket and the glass.
        const V2 q[]{{s.x,row.x},{s.y,row.x},{s.y,row.y},{s.x,row.y}};
        const float du=.030f/wide,dv=.030f/high,deep=.4f*thick;
        const bool joined=continuous && s.x==0;
        const float start=joined ? 0 : s.x+du;
        const V2 r[]{{start,row.x+dv},{s.y-du,row.x+dv},{s.y-du,row.y-dv},{start,row.y-dv}};
        const auto lip=[&](int j) {
            const V2 p=lerp(q[j],r[j],.32f);
            return at(p.x,p.y,deep+.009f);
        };
        for (int i=0;i<4;++i) {
            if (joined && i==3) continue;
            const int k=(i+1)%4;
            g.quad(at(q[i].x,q[i].y),at(q[k].x,q[k].y),at(q[k].x,q[k].y,deep),at(q[i].x,q[i].y,deep),Black);
            g.quad(at(q[i].x,q[i].y,deep),at(q[k].x,q[k].y,deep),at(r[k].x,r[k].y,deep),at(r[i].x,r[i].y,deep),Black);
            // A narrow metal retaining strip and its rubber seal, both inside the existing border.
            g.quad(at(q[k].x,q[k].y,deep),at(q[i].x,q[i].y,deep),lip(i),lip(k),steel(0x637079,.42f));
            g.quad(lip(k),lip(i),at(r[i].x,r[i].y,deep),at(r[k].x,r[k].y,deep),Black);
            g.quad(at(q[i].x,q[i].y,deep),at(q[k].x,q[k].y,deep),at(q[k].x,q[k].y,thick),at(q[i].x,q[i].y,thick),inside);
        }
        g.quad(at(r[0].x,r[0].y,deep),at(r[1].x,r[1].y,deep),at(r[2].x,r[2].y,deep),at(r[3].x,r[3].y,deep),clear(pane.shelter ? pane.shelter : std::uint8_t(105)));
    }
    piece({last,1},row);
}

void house(Geo half,std::span<const V3> foot,std::span<const V3> eave,std::span<const Side> sides,Mat skin,Mat inside,int detail,float thick,Mat pane) {
    for (std::size_t i=0;i+1<foot.size();++i) wall(half,{foot[i],foot[i+1],eave[i+1],eave[i]},sides[i].panes,sides[i].row,skin,inside,detail,thick,pane);
}

void rail(Geo g,std::span<const V3> way,float height,int wires,float spacing,Mat m,int detail,float radius) {
    if (detail>1) return;
    const int sides=detail ? 3 : 5;
    if (detail) {
        wires=std::min(wires,1);
        spacing*=2;
    }
    for (std::size_t i=0;i+1<way.size();++i) {
        const V3 a=way[i],b=way[i+1];
        const int posts=std::max(1,int(std::ceil(len(b-a)/spacing)));
        for (int k=i ? 1 : 0;k<=posts;++k) {
            const V3 p=lerp(a,b,float(k)/float(posts));
            g.tube(p,p+Up*height,.9f*radius,m,sides,false);
            if (!detail) g.box(p+Up*.012f,{3.4f*radius,3.4f*radius,.024f},m);
        }
        g.tube(a+Up*height,b+Up*height,radius,m,sides);
        for (int k=1;k<=wires;++k) {
            const V3 z=Up*(height*float(k)/float(wires+1));
            g.tube(a+z,b+z,.5f*radius,m,detail ? 3 : 4,false);
        }
    }
}

void tyreFender(Geo g,V3 p,V3 out,float radius,int detail) {
    if (detail>1) return;
    g.torus(p+out*(.30f*radius),out,.70f*radius,.30f*radius,Tyre,detail ? 8 : 14,detail ? 4 : 6);
    if (!detail) for (float s:{-1.f,1.f}) {
        const V3 side=unit(cross(Up,out))*(s*.35f*radius);
        g.tube(p+side+Up*(.7f*radius)+out*(.2f*radius),p+side*1.2f+Up*(1.9f*radius),.014f,steel(0x3a3d40),3,false);
    }
}

void lifeRing(Geo g,V3 p,V3 out,int detail) {
    if (detail>1) return;
    const Geo at=g.local(on(p+out*.07f,out));
    Geo ring=at;
    ring.torus({},{1,0,0},.29f,.075f,Orange,detail ? 8 : 20,detail ? 4 : 6);
    if (detail) return;
    for (int k=0;k<4;++k) {
        const V2 d=dir(Tau*(.125f+.25f*float(k)));
        ring.local(Frame{{0,d.x*.29f,d.y*.29f},{1,0,0},{0,-d.y,d.x},{0,-d.x,-d.y}}).box({},{.158f,.10f,.158f},White);
    }
}

void raft(Geo g,V3 p,float yaw,int detail) {
    if (detail>1) return;
    Geo at=g.local(p,yaw);
    const Mat shell{0xe6e8e6,.42f},band{0x2a2d30,.7f};
    at.tube({-.55f,0,.45f},{.55f,0,.45f},.31f,shell,detail ? 6 : 14);
    if (detail) return;
    for (float x:{-.32f,0.f,.32f}) at.tube({x-.03f,0,.45f},{x+.03f,0,.45f},.322f,band,14,false);
    for (float x:{-.32f,.32f}) {
        at.box({x,0,.07f},{.07f,.70f,.14f},Alu);
        for (float s:{-1.f,1.f}) at.beam({x,s*.33f,.05f},{x,s*.24f,.32f},.06f,.05f,Alu);
    }
    at.torus({0,0,.45f},{1,0,0},.312f,.018f,Orange,14,3);
}

void bitts(Geo g,V3 p,float yaw,float size,int detail) {
    if (detail>1) return;
    Geo at=g.local(p,yaw);
    const Mat iron{0x2b2f33,.55f,.4f};
    at.box({0,0,.04f*size},{1.5f*size,.55f*size,.08f*size},iron);
    for (float x:{-.45f,.45f}) {
        at.tube({x*size,0,0},{x*size,0,.78f*size},.17f*size,iron,detail ? 5 : 12);
        if (!detail) at.tube({x*size,0,.78f*size},{x*size,0,.86f*size},.22f*size,iron,12);
    }
    if (!detail) for (int k=0;k<3;++k) at.torus({(k%2 ? .45f : -.45f)*size,0,(.22f+.13f*float(k))*size},Up,.20f*size,.05f*size,Rope,12,4);
}

void cleat(Geo g,V3 p,float yaw,int detail) {
    if (detail) return;
    Geo at=g.local(p,yaw);
    for (float x:{-.05f,.05f}) at.tube({x,0,0},{x,0,.055f},.018f,Bright,6,false);
    at.cone({0,0,.06f},{.17f,0,.07f},.022f,.010f,Bright,6);
    at.cone({0,0,.06f},{-.17f,0,.07f},.022f,.010f,Bright,6);
}

void coil(Geo g,V3 p,float radius,int detail) {
    if (detail) return;
    for (int k=0;k<4;++k) g.torus(p+Up*(.035f+.055f*float(k)),Up,radius*(k%2 ? .92f : 1.f),.034f,Rope,14,4);
}

void winch(Geo g,V3 p,float radius,float width,Mat frame,Mat line,int detail) {
    Geo at=g.local(p);
    const float r=radius,h=.5f*width,z=1.15f*r;
    const int n=round(detail,18);
    at.tube({0,-h,z},{0,h,z},.72f*r,line,n,false);
    for (float s:{-1.f,1.f}) at.tube({0,s*h,z},{0,s*(h+.07f*r+.02f),z},r,frame,n);
    if (detail>1) return;
    for (float s:{-1.f,1.f}) {
        extrude(at,{{-.95f*r,0},{.95f*r,0},{.30f*r,1.45f*r},{-.30f*r,1.45f*r}},s*(h+.16f*r)-.05f*r,s*(h+.16f*r)+.05f*r,frame);
        if (detail) continue;
        at.tube({0,s*(h+.2f*r),z},{0,s*(h+.42f*r),z},.24f*r,steel(0x5a5f63),10);
    }
    at.box({0,0,.05f*r},{2.1f*r,width+.6f*r,.10f*r},frame);
    if (detail) return;
    // The turns of the line and the motor.
    const int turns=std::clamp(int(width/.11f),4,14);
    for (int k=0;k<turns;++k) at.torus({0,lerp(-h,h,(float(k)+.5f)/float(turns)),z},{0,1,0},.72f*r,.045f,line,16,4);
    block(at,{.1f*r,h+.62f*r,.62f*r},{.9f*r,.55f*r,1.1f*r},.06f,frame);
    at.tube({.1f*r,h+.62f*r,1.1f*r},{.1f*r,h+.62f*r,1.5f*r},.16f*r,steel(0x5a5f63),8);
}

void anchor(Geo g,V3 p,V3 out,float size,int detail) {
    if (detail>1) return;
    Geo at=g.local(on(p,out));
    const Mat iron{0x25282b,.6f,.3f};
    block(at,{.02f,0,0},{.10f,.9f*size,.9f*size},.03f,Hollow);
    at.beam({.10f,0,.42f*size},{.12f,0,-.38f*size},.10f*size,.12f*size,iron);
    for (float s:{-1.f,1.f}) {
        at.beam({.12f,0,-.36f*size},{.13f,s*.36f*size,-.18f*size},.14f*size,.10f*size,iron);
        at.beam({.13f,s*.36f*size,-.20f*size},{.12f,s*.30f*size,.14f*size},.10f*size,.08f*size,iron);
    }
}

void ladder(Geo g,V3 foot,V3 top,V3 out,Mat m,int detail) {
    if (detail>1) return;
    const V3 side=unit(cross(unit(top-foot),out))*.20f,off=out*.13f;
    for (float s:{-1.f,1.f}) {
        g.tube(foot+side*s+off,top+side*s+off,.020f,m,detail ? 3 : 5);
        if (!detail) for (V3 p:{lerp(foot,top,.08f),lerp(foot,top,.92f)}) g.tube(p+side*s,p+side*s+off,.016f,m,4,false);
    }
    const int rungs=std::max(2,int(len(top-foot)/(detail ? .6f : .3f)));
    for (int i=0;i<rungs;++i) {
        const V3 p=lerp(foot,top,(float(i)+.5f)/float(rungs))+off;
        g.tube(p-side,p+side,.014f,m,detail ? 3 : 4,false);
    }
}

void stairs(Geo g,V3 foot,V3 top,float width,Mat tread,Mat side,int detail) {
    const V3 across=unit(cross(Up,top-foot))*(.5f*width);
    if (detail>1) return g.beam(foot,top,width,.1f,side);
    for (float s:{-1.f,1.f}) g.beam(foot+across*s,top+across*s,.05f,.20f,side);
    const int n=std::max(2,int((top.z-foot.z)/(detail ? .5f : .24f)));
    const Frame run=pose({},heading((top-foot).xy()));
    for (int i=1;i<=n;++i) {
        const V3 p=lerp(foot,top,(float(i)-.4f)/float(n));
        g.local(Frame{p,run.x,run.y,run.z}).box({},{.26f,width-.02f,.045f},tread);
    }
    if (detail) return;
    for (float s:{-1.f,1.f}) {
        const V3 a=foot+across*s,b=top+across*s;
        g.tube(a+Up*.92f,b+Up*.92f,.019f,side,5);
        for (float t:{.04f,.5f,.96f}) g.tube(lerp(a,b,t),lerp(a,b,t)+Up*.92f,.016f,side,4,false);
    }
}

void hatch(Geo g,V3 p,V2 size,Mat m,int detail,float yaw) {
    if (detail>1) return;
    Geo at=g.local(p,yaw);
    block(at,{0,0,.05f},{size.x+.08f,size.y+.08f,.10f},.02f,m);
    if (detail) return;
    block(at,{0,0,.14f},{size.x,size.y,.08f},.03f,m);
    for (float s:{-.32f,.32f}) at.box({-.5f*size.x-.02f,s*size.y,.13f},{.07f,.10f,.05f},Bright);
    at.box({.5f*size.x-.07f,0,.19f},{.04f,.18f,.03f},Bright);
}

void vent(Geo g,V3 p,float height,Mat m,int detail) {
    if (detail>1) return;
    const float r=.17f*height+.03f;
    const int n=round(detail,10);
    g.tube(p,p+Up*(.72f*height),.7f*r,m,n,false);
    g.ellipsoid(p+Up*(.80f*height),{r,r,r},m,n,detail ? 3 : 6);
    g.cone(p+Up*(.80f*height)+V3{.4f*r,0,0},p+Up*(.86f*height)+V3{1.35f*r,0,0},.8f*r,1.15f*r,m,n,false);
    g.tube(p+Up*(.855f*height)+V3{1.2f*r,0,0},p+Up*(.86f*height)+V3{1.30f*r,0,0},1.02f*r,Hollow,n);
}

void louvre(Geo g,V3 p,V3 out,V2 size,int slats,Mat frame) {
    Geo at=g.local(on(p,out));
    at.box({.006f,0,0},{.016f,size.x,size.y},Hollow);
    for (float s:{-1.f,1.f}) {
        at.box({.03f,s*.5f*size.x,0},{.06f,.05f,size.y+.05f},frame);
        at.box({.03f,0,s*.5f*size.y},{.06f,size.x-.05f,.05f},frame);
    }
    for (int i=0;i<slats;++i) {
        const float z=size.y*((float(i)+.5f)/float(slats)-.5f),h=.36f*size.y/float(slats),y=.5f*size.x-.025f;
        at.quad({.045f,-y,z-h},{.045f,y,z-h},{.018f,y,z+h},{.018f,-y,z+h},frame);
    }
}

void door(Geo g,V3 foot,V3 out,V2 size,Mat m,int detail) {
    if (detail>1) return;
    Geo at=g.local(on(foot+Up*(.5f*size.y),out));
    block(at,{.015f,0,-.0f},{.05f,size.x+.12f,size.y+.10f},.02f,m);
    at.box({.045f,0,0},{.03f,size.x,size.y},m);
    if (detail) return;
    at.box({.064f,0,.24f*size.y},{.012f,.52f*size.x,.30f*size.y},Black);
    at.box({.074f,0,.24f*size.y},{.010f,.44f*size.x,.26f*size.y},glass(0x1b2a33,.3f));
    for (float z:{-.36f,-.02f,.36f}) at.box({.07f,-.47f*size.x,z*size.y},{.05f,.10f,.05f},Bright);
    at.tube({.10f,.36f*size.x,-.10f*size.y},{.10f,.36f*size.x,.02f*size.y},.014f,Bright,5);
    for (float z:{-.10f,.02f}) at.tube({.05f,.36f*size.x,z*size.y},{.10f,.36f*size.x,z*size.y},.012f,Bright,4,false);
}

void porthole(Geo g,V3 p,V3 out,float radius,int detail,bool lights) {
    if (detail>1) return;
    Geo at=g.local(on(p,out));
    const int n=round(detail,14);
    at.tube({-.05f,0,0},{.020f,0,0},radius,lights ? Mat{0xffcf94,.25f,.05f,.7f} : glass(0x16242e,.35f),n);
    if (!detail) at.torus({.014f,0,0},{1,0,0},radius,.022f,Bright,n,4);
}

void whip(Geo g,V3 p,float height,int detail) {
    if (detail>1) return;
    g.tube(p,p+Up*.16f,.035f,Plastic,detail ? 3 : 6);
    g.cone(p+Up*.14f,p+V3{-.03f*height,0,height},.016f,.005f,White,detail ? 3 : 5);
}

void dome(Geo g,V3 p,float radius,Mat m,int detail) {
    const int n=round(detail,16);
    g.cone(p,p+Up*(.55f*radius),.62f*radius,radius,m,n,false);
    g.ellipsoid(p+Up*(.95f*radius),{radius,radius,radius},m,std::max(5,n),detail==0 ? 9 : 4);
}

void floodlight(Geo g,V3 p,V3 out,int detail) {
    if (detail>1) return;
    Geo at=g.local(on(p,out));
    block(at,{0,0,0},{.12f,.30f,.20f},.03f,Plastic);
    at.box({.065f,0,0},{.02f,.25f,.15f},lit(0xfff2da,6));
}

void searchlight(Geo g,V3 p,int detail) {
    if (detail>1) return;
    const int n=round(detail,14);
    g.tube(p,p+Up*.20f,.035f,Alu,detail ? 4 : 8);
    if (!detail) for (float s:{-1.f,1.f}) g.beam(p+Up*.20f,p+V3{0,s*.18f,.34f},.04f,.03f,Alu);
    g.tube(p+V3{-.14f,0,.34f},p+V3{.13f,0,.34f},.155f,White,n);
    g.tube(p+V3{.10f,0,.34f},p+V3{.145f,0,.34f},.135f,lit(0xf4f8ff,3),n);
}

void horns(Geo g,V3 p,int detail) {
    if (detail) return;
    for (float s:{-1.f,1.f}) {
        const float l=s>0 ? .52f : .40f;
        g.cone(p+V3{0,s*.08f,.09f},p+V3{l,s*.08f,.09f},.020f,.070f,Bright,8,false);
        bore(g,p+V3{0,s*.08f,.09f},p+V3{l,s*.08f,.09f},.018f,.066f,Hollow,8);
        g.tube(p+V3{.04f,s*.08f,0},p+V3{.04f,s*.08f,.09f},.018f,Bright,4,false);
    }
}

void lamp(Geo g,V3 p,Mat m,int detail,float radius) {
    if (detail>1) return;
    g.tube(p,p+Up*(1.6f*radius),radius,m,detail ? 4 : 8);
    if (!detail) g.tube(p+Up*(1.6f*radius),p+Up*(2.1f*radius),1.15f*radius,Plastic,8);
}

void sideLights(Geo g,V3 p,int detail) {
    if (detail>1) return;
    for (float s:{1.f,-1.f}) {
        const V3 at{p.x,s*p.y,p.z};
        g.box(at+V3{-.02f,-s*.02f,0},{.30f,.05f,.18f},Plastic);
        g.box(at+V3{0,s*.03f,0},{.13f,.07f,.11f},s>0 ? Starboard : Port);
    }
}

void flag(Geo g,V3 foot,float height,V2 size,Mat m,int detail) {
    if (detail>1) return;
    const V3 top=foot+V3{-.12f*height,0,height};
    g.tube(foot,top,.018f,Bright,detail ? 3 : 6);
    if (!detail) g.ellipsoid(top,{.035f,.035f,.035f},Bronze,8,4);
    const int n=detail ? 2 : 7;
    const auto at=[&](float u,float v) {return top+V3{-u*size.x-.12f*v*size.y,.14f*size.x*u*std::sin(6*u+1.2f*v),-.05f-v*size.y-.16f*u*u*size.x};};
    for (int i=0;i<n;++i) {
        const float a=float(i)/float(n),b=float(i+1)/float(n);
        for (float s:{1.f,-1.f}) {
            const V3 off{0,s*.004f,0};
            if (s<0) g.quad(at(b,1)+off,at(a,1)+off,at(a,0)+off,at(b,0)+off,m);
            else g.quad(at(b,0)+off,at(a,0)+off,at(a,1)+off,at(b,1)+off,m);
        }
    }
}

void screen(Geo at,V2 size,int kind) {
    const float w=.5f*size.x,h=.5f*size.y;
    at.box({-.012f,0,0},{.024f,size.x+.03f,size.y+.03f},Black);
    // Seen from +X, right is -Y.
    const auto quad=[&](V2 a,V2 b,V2 c,V2 d,float up,Mat m) {
        const auto p=[&](V2 q) {return V3{up,-q.x*w,q.y*h};};
        at.quad(p(d),p(c),p(b),p(a),m);
    };
    const auto area=[&](V2 low,V2 high,float up,Mat m) {quad(low,{high.x,low.y},high,{low.x,high.y},up,m);};
    const RGB back[]{0x05130f,0x0d3a4c,0x0b1016,0x07172e};
    const int mode=kind%4;
    area({-1,-1},{1,1},.010f,Mat{back[mode],.25f,0,.9f});
    if (mode==0) {
        const float r=.88f*h;
        for (int i=0;i<36;++i) {
            const V2 a=dir(Tau*float(i)/36),b=dir(Tau*float(i+1)/36);
            const auto p=[](V2 d,float k) {return V3{.016f,-d.x*k,d.y*k};};
            for (float ring:{1.f,.62f,.28f})
                at.quad(p(a,ring*r-.003f),p(b,ring*r-.003f),p(b,ring*r),p(a,ring*r),lit(0x1c9a5c,.9f));
            const V2 edge=a+right(a)*.024f;
            const float tip=(i%3 ? 1.055f : 1.11f)*r;
            at.quad(p(a,r),p(edge,r),p(edge,tip),p(a,tip),lit(0x74c9a2,1));
        }
        for (int i=0;i<4;++i) {
            const V2 a=dir(1.1f+.16f*float(i)),b=dir(1.1f+.16f*float(i+1));
            at.tri({.018f,0,0},{.018f,-b.x*r,b.y*r},{.018f,-a.x*r,a.y*r},lit(tint(0x2fe58a,.25f+.2f*float(i)),1));
        }
        for (V2 p:{V2{.35f,.3f},{-.4f,.55f},{-.2f,-.5f},{.5f,-.2f}}) area(p*.7f-V2{.05f,.06f},p*.7f+V2{.05f,.06f},.020f,lit(0xd8ff7a,1.6f));
    } else if (mode==1) {
        const Mat land{0xb99a4e,.3f,0,.9f},shoal{0x2b7f93,.3f,0,.9f},way=lit(0xff4fa0,1.4f);
        quad({-1,-1},{-.55f,-1},{-.30f,.2f},{-1,.5f},.014f,shoal);
        quad({-1,-1},{-.70f,-1},{-.48f,.1f},{-1,.3f},.018f,land);
        quad({.45f,.2f},{1,-.1f},{1,1},{.55f,1},.014f,shoal);
        quad({.62f,.4f},{1,.2f},{1,1},{.70f,1},.018f,land);
        quad({-.10f,-.9f},{-.06f,-.9f},{.12f,.1f},{.08f,.1f},.018f,way);
        quad({.08f,.1f},{.12f,.1f},{.30f,.9f},{.26f,.9f},.018f,way);
        area({-.02f,-.42f},{.08f,-.25f},.022f,lit(0xffffff,1.6f));
    } else if (mode==2) {
        for (int i=0;i<4;++i) {
            const float x=-.75f+.5f*float(i),fill=.35f+.13f*float(i*7%4);
            area({x-.13f,-.7f},{x+.13f,.55f},.014f,Mat{0x1f2b33,.3f,0,.8f});
            area({x-.13f,-.7f},{x+.13f,-.7f+1.25f*fill},.018f,lit(i==3 ? 0xffa531 : 0x45c8ff,1.1f));
            area({x-.10f,.68f},{x+.10f,.82f},.014f,lit(0xdfe8ec,.9f));
            for (int k=0;k<=5;++k) {
                const float y=-.7f+.25f*float(k);
                area({x-.20f,y-.009f},{x-.15f,y+.009f},.014f,lit(0x89a5af,.9f));
            }
        }
    } else {
        // Echo sounder, with a strong return from the seabed below the surface clutter.
        for (int i=0;i<5;++i) {
            const float y=.8f-.4f*float(i);
            area({-1,y-.006f},{1,y+.006f},.013f,lit(0x24415a,.8f));
            area({-.97f,y-.014f},{-.90f,y+.014f},.015f,lit(0x99b9ca,1));
        }
        const auto bed=[](float x) {return -.24f+.18f*std::sin(4*x)+.04f*std::sin(17*x);};
        for (int i=0;i<32;++i) {
            const float a=float(i)/16-1,b=float(i+1)/16-1;
            quad({a,-1},{b,-1},{b,bed(b)},{a,bed(a)},.017f,lit(0x613526,.8f));
            quad({a,bed(a)},{b,bed(b)},{b,bed(b)+.07f},{a,bed(a)+.07f},.017f,lit(0xf6aa43,1.1f));
            area({a,.72f-.04f*float(i*7%5)},{b,.82f},.017f,lit(0x4089ac,.9f));
        }
    }
}

void console(Geo g,V3 p,float width,int screens,Mat body,int detail,float throttles) {
    if (detail>1) return;
    Geo at=g.local(p);
    const float w=.5f*width;
    extrude(at,{{0,0},{-.04f,.82f},{.02f,.90f},{.36f,1.02f},{.52f,1.30f},{.62f,1.31f},{.66f,.0f}},-w,w,body);
    if (detail) return;
    at.box({.01f,0,.05f},{.06f,width+.02f,.10f},Hollow);
    const V3 desk=unit(V3{-.12f,0,.34f}),face=unit(V3{-.28f,0,.16f});
    const float step=width/float(screens);
    for (int i=0;i<screens;++i) {
        const float y=-w+step*(float(i)+.5f);
        Geo pane=at.local(on(V3{.44f,y,1.165f}+face*.012f,face));
        screen(pane,{std::min(.40f,step-.07f),.25f},i);
        // Switches with their lamps on the desk below.
        Geo flat=at.local(on(V3{.20f,y,.963f}+desk*.004f,desk));
        flat.box({0,0,0},{.012f,std::min(.40f,step-.06f),.16f},Dash);
        for (int k=0;k<6;++k) flat.box({.012f,-.14f+.056f*float(k),.045f},{.016f,.026f,.026f},k==i ? lit(0xff6a3a,1.6f) : k%3==2 ? lit(0x5fe0a0,1.2f) : Alu);
        for (int k=0;k<3;++k) flat.tube({.005f,-.10f+.10f*float(k),-.035f},{.030f,-.10f+.10f*float(k),-.035f},.020f,Plastic,8);
    }
    for (float s:{-1.f,1.f}) {
        const V3 foot{.14f,throttles+.045f*s,.94f};
        at.box({.14f,throttles+.045f*s,.95f},{.16f,.05f,.05f},Alu);
        at.beam(foot,foot+V3{.05f,0,.17f},.014f,.018f,Bright);
        at.ellipsoid(foot+V3{.05f,0,.18f},{.024f,.024f,.024f},Black,8,4);
    }
}

void chair(Geo g,V3 p,Mat cloth,int detail) {
    if (detail) return;
    Geo at=g.local(p);
    at.tube({0,0,0},{0,0,.05f},.25f,Alu,12);
    at.tube({0,0,.05f},{0,0,.52f},.055f,Bright,8,false);
    block(at,{.02f,0,.60f},{.50f,.52f,.16f},.05f,cloth);
    extrude(at,{{-.24f,.60f},{-.12f,.60f},{-.24f,1.30f},{-.34f,1.29f}},-.24f,.24f,cloth);
    extrude(at,{{-.25f,1.33f},{-.35f,1.32f},{-.375f,1.52f},{-.29f,1.53f}},-.14f,.14f,cloth);
    // Stitching, and rests for the arms.
    const Mat thread{mixColor(cloth.color,0xd8c8a8,.5f),.8f};
    for (float y:{-.09f,.09f}) {
        at.beam({-.113f,y,.72f},{-.222f,y,1.27f},.008f,.008f,thread);
        at.box({.02f,y,.682f},{.40f,.008f,.006f},thread);
    }
    for (float s:{-1.f,1.f}) {
        at.beam({-.18f,s*.29f,.86f},{.20f,s*.29f,.84f},.07f,.05f,cloth);
        at.beam({-.18f,s*.27f,.60f},{-.18f,s*.29f,.86f},.04f,.03f,Alu);
    }
    at.box({.30f,0,.26f},{.16f,.34f,.02f},Alu);
    at.beam({0,0,.20f},{.28f,0,.25f},.04f,.03f,Alu);
}

void helmsman(Watercraft& out,V3 at,int detail,bool seated) {
    out.parts.push_back({Watercraft::Moves::Crew,at,{},0});
    skipper(Geo{out.parts.back().mesh},seated,detail);
}

void helmWheel(Watercraft& out,V3 pivot,float radius,Mat rim,int detail) {
    if (detail) return;
    // The steering pump stays bolted to the sloping desk as the shaft turns.
    Geo pump=Geo{out.body}.local(pivot);
    pump.cone({.14f,0,-.25f},{.14f,0,0},.066f,.043f,Plastic,12);
    pump.tube({.085f,0,0},{.19f,0,0},.049f,Plastic,16);
    pump.tube({.078f,0,0},{.088f,0,0},.041f,Alu,16);
    out.parts.push_back({Watercraft::Moves::Wheel,pivot,{},0});
    Geo g{out.parts.back().mesh};
    g.torus({},{1,0,0},radius,.016f,rim,40,8);
    g.tube({-.015f,0,0},{.03f,0,0},.045f,Bright,24);
    g.tube({-.020f,0,0},{-.015f,0,0},.028f,Black,20);
    for (int i=0;i<6;++i) {
        const V2 d=dir(Tau*float(i)/6)*.036f;
        g.tube({-.017f,d.x,d.y},{-.015f,d.x,d.y},.0035f,Plastic,6);
    }
    for (int i=0;i<3;++i) {
        const V2 d=dir(Tau*(.25f+float(i)/3));
        g.beam({},{0,d.x*radius,d.y*radius},.012f,.030f,Bright);
    }
    g.tube({.03f,0,0},{.085f,0,0},.025f,Alu,12);
}

void radar(Watercraft& out,V3 foot,float width,Mat m,int detail) {
    Geo body{out.body};
    if (detail<2) block(body,foot+Up*.13f,{.34f,.30f,.26f},.05f,m);
    out.parts.push_back({Watercraft::Moves::Radar,foot+Up*.27f,{},0});
    Geo g{out.parts.back().mesh};
    if (detail<2) g.tube({0,0,-.02f},{0,0,.06f},.05f,Alu,detail ? 4 : 8);
    if (detail) return g.box({.02f,0,.11f},{.10f,width,.11f},m);
    extrude(g,{{-.06f,.055f},{.055f,.055f},{.075f,.085f},{.075f,.145f},{.05f,.17f},{-.06f,.17f}},-.5f*width,.5f*width,m);
    g.box({.079f,0,.115f},{.006f,width-.10f,.04f},Mat{0x33383c,.5f});
}

void propeller(Watercraft& out,V3 pivot,float radius,int blades,float side,Mat m,int detail,Watercraft::Moves how,float chord) {
    out.parts.push_back({how,pivot,{},side});
    Geo g{out.parts.back().mesh};
    const float hand=side<0 ? -1.f : 1.f;
    const int strips=detail==0 ? 6 : detail==1 ? 3 : 1;
    g.tube({-.14f*radius,0,0},{.12f*radius,0,0},.17f*radius,m,round(detail,12),false);
    g.cone({-.14f*radius,0,0},{-.42f*radius,0,0},.17f*radius,.02f*radius,m,round(detail,12));
    g.cone({.12f*radius,0,0},{.20f*radius,0,0},.17f*radius,.09f*radius,m,round(detail,12));
    for (int k=0;k<blades;++k) {
        const V2 d=dir(Tau*float(k)/float(blades));
        const V3 r{0,d.x,d.y},t{0,-d.y*hand,d.x*hand};
        const auto at=[&](float s,float w,float lift) {
            const float reach=lerp(.14f,1.f,s),turn=std::atan(.30f/reach);
            const float wide=chord*radius*section(s,{{0,.42f},{.55f,1},{.85f,.86f},{1,.34f}});
            const V3 c=t*std::cos(turn)+V3{std::sin(turn),0,0},n=t*-std::sin(turn)+V3{std::cos(turn),0,0};
            const float thick=.045f*radius*(1-.75f*s)*(1-4*(w-.5f)*(w-.5f))+.004f*radius;
            return r*(radius*reach)+c*(wide*(w-.5f))+n*(lift*thick);
        };
        const int cuts=detail ? 1 : 3;
        for (float face:{1.f,-1.f}) for (int i=0;i<strips;++i) for (int j=0;j<cuts;++j) {
            const float a=float(i)/float(strips),b=float(i+1)/float(strips),p=float(j)/float(cuts),q=float(j+1)/float(cuts);
            const V3 c[]{at(a,p,face),at(b,p,face),at(b,q,face),at(a,q,face)};
            if (face*hand<0) g.quad(c[3],c[2],c[1],c[0],m);
            else g.quad(c[0],c[1],c[2],c[3],m);
        }
    }
}

void rudder(Watercraft& out,V3 pivot,float chord,float depth,Mat m,float side) {
    out.parts.push_back({Watercraft::Moves::Rudder,pivot,{},side});
    Geo g{out.parts.back().mesh};
    const float f=.28f*chord,a=-.72f*chord,w=.055f*chord+.01f;
    const auto cut=[&](float z,float k) {return std::array<V3,6>{V3{f*k,0,z},{.1f*chord*k,w,z},{a*k,.012f,z},{a*k,-.012f,z},{.1f*chord*k,-w,z},{f*k,0,z}};};
    const auto low=cut(-depth,.82f),high=cut(0,1);
    for (std::size_t i=0;i+1<low.size();++i) g.quad(low[i],low[i+1],high[i+1],high[i],m);
    for (std::size_t i=1;i+2<low.size();++i) {
        g.tri(high[0],high[i],high[i+1],m);
        g.tri(low[0],low[i+1],low[i],m);
    }
    g.tube({0,0,-.02f},{0,0,.35f*chord+.05f},.06f*chord+.01f,m,8,false);
}

void jet(Watercraft& out,V3 mouth,float radius,float side,int detail) {
    Geo body{out.body};
    const int n=round(detail,14);
    if (detail<2) {
        body.tube(mouth+V3{.55f,0,0},mouth+V3{-.05f,0,0},1.35f*radius,Alu,n);
        if (!detail) for (int i=0;i<8;++i) {
            const V2 d=dir(Tau*float(i)/8)*(1.2f*radius);
            body.tube(mouth+V3{-.05f,d.x,d.y},mouth+V3{-.08f,d.x,d.y},.018f,Bright,6);
        }
    }
    out.parts.push_back({Watercraft::Moves::Rudder,mouth,{},side});
    Geo g{out.parts.back().mesh};
    g.cone({-.02f,0,0},{-.52f,0,0},1.1f*radius,.82f*radius,Alu,n,false);
    bore(g,{-.52f,0,0},{-.10f,0,0},.72f*radius,.95f*radius,Hollow,n);
    if (detail>1) return;
    g.torus({-.52f,0,0},{1,0,0},.77f*radius,.05f*radius,Bright,n,4);
    // The bucket that sends the water forward again, tipped up.
    for (float s:{-1.f,1.f}) g.beam({-.12f,s*1.18f*radius,.1f*radius},{-.72f,s*1.10f*radius,.75f*radius},.05f,.4f*radius,Alu);
    extrude(g,{{-.45f,1.15f*radius},{-.92f,.72f*radius},{-.98f,.86f*radius},{-.48f,1.32f*radius}},-1.12f*radius,1.12f*radius,Alu);
    if (!detail) g.tube({.0f,.5f*radius,1.35f*radius},{-.42f,.5f*radius,1.15f*radius},.03f,Bright,6);
}

} // namespace night::ship

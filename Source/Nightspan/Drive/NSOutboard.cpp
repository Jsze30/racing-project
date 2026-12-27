#include "NSOutboard.h"

namespace night {

V3 curve(std::span<const V3> stations,float t) {
    const int n=int(stations.size())-1;
    const float s=sat(t)*float(n);
    const int i=std::min(int(s),n-1);
    const float f=s-float(i);
    // Tangents never pass a neighbour, so a chine cannot dip below the points it was drawn through.
    const auto axis=[&](float V3::*c) {
        const auto rise=[&](int k) {return stations[k+1].*c-stations[k].*c;};
        const auto tangent=[&](int k) {
            if (k==0) return rise(0);
            if (k==n) return rise(n-1);
            const float a=rise(k-1),b=rise(k);
            return a*b<=0 ? 0.f : 2*a*b/(a+b);
        };
        const float a=stations[i].*c,b=stations[i+1].*c;
        return lerp(a,b,f*f*(3-2*f))+f*(1-f)*lerp(tangent(i),-tangent(i+1),f);
    };
    return {axis(&V3::x),axis(&V3::y),axis(&V3::z)};
}

void sweep(Geo g,std::span<const Sweep> path,Mat m,int sides,int steps,float square,V3 up) {
    const int n=int(path.size())-1,rings=std::max(1,n*steps);
    std::vector<V3> spine,size;
    for (const auto& s:path) spine.push_back(s.p),size.push_back({s.wide,s.high,0});
    const float power=lerp(1.f,.28f,square);
    std::vector<Frame> frame;
    std::vector<V3> half;
    for (int i=0;i<=rings;++i) {
        const float t=float(i)/float(rings);
        const V3 x=unit(curve(spine,t+.01f)-curve(spine,t-.01f),{1,0,0});
        const V3 y=unit(cross(up,x),{0,1,0});
        frame.push_back({curve(spine,t),x,y,cross(x,y)});
        half.push_back(curve(size,t));
    }
    const auto round=[&](float a) {
        const auto soft=[&](float v) {return std::copysign(std::pow(std::abs(v),power),v);};
        return V2{soft(std::cos(a)),soft(std::sin(a))};
    };
    const auto at=[&](int i,int j) {
        const V2 r=round(Tau*float(j%sides)/float(sides));
        return frame[i].point({0,r.x*half[i].x,r.y*half[i].y});
    };
    const auto base=std::uint32_t(g.mesh.vertices.size());
    for (int i=0;i<=rings;++i) for (int j=0;j<=sides;++j) {
        const V3 along=at(std::min(i+1,rings),j)-at(std::max(i-1,0),j),around=at(i,j+1)-at(i,j+sides-1);
        g.vertex(at(i,j),cross(around,along),{float(j)/float(sides),float(i)/float(rings)},m);
    }
    const auto row=std::uint32_t(sides+1);
    for (int i=0;i<rings;++i) for (int j=0;j<sides;++j) {
        const auto a=base+std::uint32_t(i)*row+std::uint32_t(j);
        g.face(a,a+1,a+row);
        g.face(a+1,a+row+1,a+row);
    }
    for (int end:{0,rings}) {
        if (half[end].x*half[end].y<1.e-6f) continue;
        const V3 n0=frame[end].x*(end ? 1.f : -1.f);
        const auto rim=std::uint32_t(g.mesh.vertices.size());
        for (int j=0;j<sides;++j) g.vertex(at(end,j),n0,round(Tau*float(j)/float(sides)),m);
        for (std::uint32_t j=2;j<std::uint32_t(sides);++j) end ? g.face(rim,rim+j-1,rim+j) : g.face(rim,rim+j,rim+j-1);
    }
}

void pipe(Geo g,std::initializer_list<V3> path,float radius,Mat m,int sides,int steps) {
    std::vector<Sweep> stations;
    for (const V3& p:path) stations.push_back({p,radius,radius});
    // A pipe that stands up has its reference across, or its rings would twist.
    const V3 run=unit(path.end()[-1]-*path.begin(),{1,0,0});
    sweep(g,stations,m,sides,steps,0,std::abs(run.z)>.8f ? V3{1,0,0} : Up);
}

void cushion(Geo g,V3 center,V3 size,float round,Mat m,int bevel) {
    const float r=std::min({round,.499f*size.x,.499f*size.y,.499f*size.z});
    if (bevel<=0 || r<=0) {g.box(center,size,m); return;}
    const int n=2*bevel+1; // Quads along one edge of a face, the middle one flat.
    for (int face=0;face<6;++face) {
        const int axis=face/2;
        const float sign=face%2 ? 1.f : -1.f;
        const auto pick=[&](float a,float b,float c) {return axis==0 ? V3{a,b,c} : axis==1 ? V3{c,a,b} : V3{b,c,a};};
        const auto start=std::uint32_t(g.mesh.vertices.size());
        const auto lean=[&](int i) { // Direction in the round edge and the side of the flat middle.
            const float a=i<=bevel ? float(i-bevel)/float(bevel) : float(i-bevel-1)/float(bevel);
            return V2{std::tan(a*.25f*Pi),i<=bevel ? -1.f : 1.f};
        };
        for (int i=0;i<=n;++i) for (int j=0;j<=n;++j) {
            const V2 a=lean(i),b=lean(j);
            const V3 dirn=unit(pick(sign,a.x,b.x)),side=pick(sign,a.y,b.y);
            const V3 core{(.5f*size.x-r)*side.x,(.5f*size.y-r)*side.y,(.5f*size.z-r)*side.z};
            g.vertex(center+core+dirn*r,dirn,{float(i)/float(n),float(j)/float(n)},m);
        }
        for (int i=0;i<n;++i) for (int j=0;j<n;++j) {
            const auto a=start+std::uint32_t(i*(n+1)+j),b=a+std::uint32_t(n+1);
            if (sign>0) g.face(a,b,b+1),g.face(a,b+1,a+1);
            else g.face(a,b+1,b),g.face(a,a+1,b+1);
        }
    }
}

void cleat(Geo g,V3 p,float yaw,float size,int detail) {
    if (detail==2) return;
    const Mat polished=steel(0xc9d0d4,.22f);
    Geo c=g.local(p,yaw);
    if (detail) {
        c.box({0,0,.35f*size},{size,.16f*size,.14f*size},polished);
        for (float s:{-.2f,.2f}) c.box({s*size,0,.14f*size},{.14f*size,.14f*size,.30f*size},polished);
        return;
    }
    for (float s:{-1.f,1.f}) c.cone({.20f*size*s,0,0},{.17f*size*s,0,.28f*size},.11f*size,.07f*size,polished,8,false);
    sweep(c,{{{-.52f*size,0,.36f*size},.04f*size,.03f*size},{{-.30f*size,0,.31f*size},.075f*size,.065f*size},{{.30f*size,0,.31f*size},.075f*size,.065f*size},{{.52f*size,0,.36f*size},.04f*size,.03f*size}},polished,8,2);
}

void sideLight(Geo g,V3 p,float yaw,RGB color,int detail) {
    Geo l=g.local(p,yaw);
    cushion(l,{0,0,0},{.026f,.066f,.032f},.008f,Mat{0x101317,.4f},detail ? 0 : 1);
    cushion(l,{.011f,0,0},{.018f,.052f,.020f},.006f,lit(color,3),detail ? 0 : 1);
}

void helmWheel(Geo g,V3 hub,float rake,float radius,Mat rim,int detail) {
    const V3 axis{-std::cos(rake),0,std::sin(rake)},high=cross(axis,V3{0,1,0});
    const V3 up=high.z>0 ? high : -high;
    const Mat spoke=steel(0xb9c1c6,.24f),cap{0x14171a,.5f};
    g.torus(hub+axis*.030f,axis,radius,.016f,rim,detail==0 ? 30 : detail==1 ? 14 : 7,detail==0 ? 8 : 4);
    if (detail==2) return;
    g.tube(hub-axis*.10f,hub,.026f,cap,detail ? 6 : 12);
    g.tube(hub-axis*.004f,hub+axis*.014f,.046f,cap,detail ? 8 : 18);
    for (float a:{.5f*Pi,.5f*Pi+Tau/3,.5f*Pi-Tau/3}) {
        const V3 ray=up*std::sin(a)+V3{0,1,0}*std::cos(a);
        g.beam(hub+ray*.03f,hub+axis*.028f+ray*(radius-.004f),.026f,.008f,spoke);
    }
    if (detail==0) g.tube(hub+axis*.014f,hub+axis*.017f,.030f,spoke,16);
}

void fender(Geo g,V3 top,float length,float radius,Mat m,int detail) {
    const int sides=detail ? 7 : 14;
    const V3 low=top-Up*length;
    sweep(g,{{low,.35f*radius,.35f*radius},{low+Up*.35f*radius,.85f*radius,.85f*radius},{low+Up*radius,radius,radius},{top-Up*radius,radius,radius},{top-Up*.35f*radius,.85f*radius,.85f*radius},{top,.35f*radius,.35f*radius}},
          m,sides,detail ? 1 : 2,0,{1,0,0});
    if (detail==0) {
        const Mat blue{0x1d3f7a,.6f};
        g.tube(top-Up*.01f,top+Up*.05f,.24f*radius,blue,8);
        g.tube(low+Up*.01f,low-Up*.04f,.24f*radius,blue,8);
    }
}

void gauge(Geo g,V3 p,V3 face,float radius,RGB light,int detail) {
    const V3 z=unit(face,Up),x=unit(cross(z,Up),{0,1,0});
    Geo d=g.local(Frame{p,x,cross(z,x),z});
    const int sides=detail ? 8 : 18;
    d.tube({0,0,-.01f},{0,0,.008f},radius,steel(0xb6bec3,.22f),sides);
    d.tube({0,0,.008f},{0,0,.0115f},.88f*radius,Mat{0x0b0f13,.25f,0,.25f},sides);
    if (detail) return;
    for (int i=0;i<9;++i) {
        const V2 a=dir(lerp(-.7f,Pi+.7f,float(i)/8));
        d.beam({a.x*.66f*radius,a.y*.66f*radius,.0165f},{a.x*.80f*radius,a.y*.80f*radius,.0165f},.07f*radius,.001f,lit(0xe9f2f6,1.6f));
    }
    const V2 n=dir(2.3f);
    d.beam({0,0,.018f},{n.x*.70f*radius,n.y*.70f*radius,.018f},.06f*radius,.002f,lit(light,2.4f));
}

void propeller(Geo g,int blades,float radius,float chord,float pitch,Mat m,int detail) {
    const int nu=detail==0 ? 8 : detail==1 ? 3 : 1,nv=detail==0 ? 3 : 1;
    for (int b=0;b<blades;++b) {
        const float a=Tau*float(b)/float(blades);
        const V3 ray{0,std::cos(a),std::sin(a)},round{0,-std::sin(a),std::cos(a)};
        const auto blade=[&](float u,float v) {
            const float r=lerp(.16f*radius,radius,u),twist=std::atan(pitch/(Tau*r));
            const float half=.5f*chord*radius*(u<.55f ? lerp(.62f,1.f,smooth(0,.55f,u)) : std::sqrt(std::max(.012f,1-std::pow((u-.55f)/.452f,2.f))));
            const float w=2*v-1;
            return ray*(r-.10f*radius*w*w*u)+(round*std::cos(twist)+V3{std::sin(twist),0,0})*(half*w);
        };
        patch(g,m,nu,nv,blade,detail==0);
        if (detail==0) patch(g,m,nu,nv,[&](float u,float v) {return blade(u,v)+(V3{std::cos(.6f),0,0}-round*std::sin(.6f))*(.016f*radius*(1-u)*std::sin(Pi*v));});
    }
}

void outboard(Watercraft& out,const Outboard& o,int detail) {
    const float k=o.height/1.7f;
    const int sides=detail==0 ? 16 : 8,steps=detail==0 ? 2 : 1;
    const Mat leg{0x1a1d21,.36f,.25f},dark{0x0a0c0e,.7f},steelBlade=steel(0xb9c0c5,.20f);
    const V3 shaft=V3{-.655f,0,-.800f}*k;
    Watercraft::Part screw{Watercraft::Moves::Screw,o.pivot+shaft,{},o.side,o.pivot,true};
    Geo p{screw.mesh,{{},{k,0,0},{0,k,0},{0,0,k}}};
    if (detail<2) p.cone({.012f,0,0},{-.10f,0,0},.052f,.040f,steelBlade,detail ? 6 : 14);
    propeller(p,detail==2 ? 3 : 4,.185f,.72f,.44f,steelBlade,detail);
    out.parts.push_back(std::move(screw));

    Watercraft::Part engine{Watercraft::Moves::Outboard,o.pivot,{},o.side};
    Geo g{engine.mesh,{{},{k,0,0},{0,k,0},{0,0,k}}};
    const V3 ahead{1,0,0};
    if (detail==2) {
        sweep(g,{{{-.345f,0,.02f},.17f,.26f},{{-.36f,0,.38f},.19f,.30f},{{-.385f,0,.70f},.12f,.20f}},o.cowl,5,1,.2f,ahead);
        g.beam({-.33f,0,.03f},{-.40f,0,-.94f},.07f,.22f,leg);
        g.box({-.36f,0,-.80f},{.54f,.12f,.12f},leg);
        out.parts.push_back(std::move(engine));
        return;
    }
    // Cowl with its shoulders aft, on a dark lower tray.
    sweep(g,{{{-.345f,0,.105f},.176f,.262f},{{-.355f,0,.20f},.191f,.288f},{{-.365f,0,.38f},.196f,.300f},{{-.372f,0,.54f},.184f,.286f},{{-.385f,0,.655f},.150f,.238f},{{-.395f,0,.712f},.086f,.150f},{{-.40f,0,.722f},.030f,.060f}},o.cowl,sides,steps,.34f,ahead);
    sweep(g,{{{-.335f,0,-.085f},.092f,.170f},{{-.335f,0,-.02f},.150f,.228f},{{-.342f,0,.09f},.182f,.268f},{{-.345f,0,.112f},.182f,.268f}},leg,sides,detail ? 1 : 2,.30f,ahead);
    // Leg, plates, gearcase and skeg.
    sweep(g,{{{-.330f,0,-.06f},.080f,.160f},{{-.345f,0,-.24f},.058f,.142f},{{-.365f,0,-.46f},.038f,.128f},{{-.390f,0,-.64f},.030f,.128f},{{-.395f,0,-.80f},.028f,.140f}},leg,detail==0 ? 14 : 6,steps,.12f,ahead);
    sweep(g,{{{-.06f,0,-.628f},.020f,.007f},{{-.22f,0,-.628f},.080f,.008f},{{-.60f,0,-.628f},.130f,.008f},{{-.80f,0,-.628f},.105f,.007f}},leg,detail ? 6 : 10,detail ? 1 : 3,.5f);
    sweep(g,{{{-.20f,0,-.470f},.030f,.005f},{{-.36f,0,-.470f},.075f,.006f},{{-.52f,0,-.470f},.040f,.005f}},leg,8,detail ? 1 : 2,.3f);
    sweep(g,{{{-.08f,0,-.800f},.006f,.006f},{{-.13f,0,-.800f},.042f,.042f},{{-.27f,0,-.800f},.066f,.066f},{{-.50f,0,-.800f},.066f,.066f},{{-.645f,0,-.800f},.052f,.052f}},leg,detail==0 ? 14 : 6,steps);
    sweep(g,{{{-.38f,0,-.84f},.014f,.135f},{{-.42f,0,-.92f},.009f,.095f},{{-.46f,0,-.98f},.004f,.050f}},leg,detail==0 ? 8 : 4,1,0,ahead);
    // Swivel, clamp and hoses toward the splash well.
    g.tube({-.075f,0,-.34f},{-.075f,0,.05f},.040f,leg,detail ? 6 : 12);
    for (float s:{-1.f,1.f}) {
        g.beam({.015f,.125f*s,.03f},{-.070f,.125f*s,-.33f},.030f,.075f,leg);
        g.beam({-.14f,.060f*s,-.02f},{-.02f,.105f*s,-.02f},.035f,.055f,leg);
    }
    g.beam({-.17f,0,-.29f},{-.05f,0,-.29f},.16f,.06f,leg);
    if (detail==0) {
        for (float s:{-1.f,1.f}) {
            // Stripe, badge and the air intakes under the shoulders.
            const auto shell=[&](float x,float z) {return V3{x,s*(.196f-.030f*smooth(.42f,.62f,z)-.12f*std::pow(std::abs((x+.365f)/.30f),4.f)+.012f),z};};
            patch(g,Mat{o.flash,.26f,.4f},10,1,[&](float u,float v) {const float x=lerp(-.57f,-.15f,u); return shell(x,.30f+.05f*u+(.012f+.030f*(1-u))*v);},s>0);
            g.text({-.36f,s*.2155f,.435f},{s,0,0},Up,o.name,.120f,Mat{o.flash,.3f,.3f},.66f);
            for (int i=0;i<4;++i) g.box({-.605f+.004f*float(i),s*(.120f-.002f*float(i)),.50f+.030f*float(i)},{.075f,.035f,.010f},dark);
            g.tube({-.13f,s*.0f,.02f},{-.02f,s*.05f,.06f},.018f,dark,8);
        }
        g.box({-.665f,0,.24f},{.020f,.10f,.05f},dark);
        for (int i=0;i<3;++i) g.tube({-.32f-.05f*float(i),.029f,-.72f},{-.32f-.05f*float(i),.034f,-.72f},.008f,dark,6);
    }
    out.parts.push_back(std::move(engine));
}

} // namespace night

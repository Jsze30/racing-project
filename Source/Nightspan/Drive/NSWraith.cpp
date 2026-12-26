#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat carbon{0x272c31,.39f,.22f};
constexpr Mat wraithGraphite=steel(0x43494c,.35f);
constexpr Mat machined=steel(0xd8d2c4,.22f);
constexpr Mat bronze=steel(0xb77b4e,.30f);
constexpr Mat joint{0x0e1319,.52f,.12f};
constexpr Mat cyan=lit(0x27daff,2.1f);

// Cross sections look forward from the tail. Start on the inboard wall,
// follow the keel out to the shoulder, then return over the crown.
constexpr V2 sparProfile[]{
    {0,.22f},{.014f,.14f},{.05f,.086f},{.15f,.032f},{.32f,0},
    {.51f,.01f},{.63f,.037f},{.70f,.076f},{.928f,.314f},{.964f,.368f},
    {.988f,.435f},{1,.51f},{1,.57f},{.99f,.62f},{.968f,.654f},
    {.80f,.831f},{.687f,.903f},{.545f,.96f},{.413f,.989f},{.265f,1},
    {.132f,.994f},{.063f,.975f},{.022f,.94f},{0,.867f}
};

constexpr V2 oval[]{
    {0,.33f},{.012f,.18f},{.047f,.08f},{.118f,.024f},{.245f,0},
    {.755f,0},{.882f,.024f},{.953f,.08f},{.988f,.18f},{1,.33f},
    {1,.67f},{.988f,.82f},{.953f,.92f},{.882f,.976f},{.755f,1},
    {.245f,1},{.118f,.976f},{.047f,.92f},{.012f,.82f},{0,.67f}
};

constexpr V2 chamfer[]{
    {0,.14f},{.08f,0},{.92f,0},{1,.14f},{1,.86f},{.92f,1},{.08f,1},{0,.86f}
};

struct WraithSection {
    float x, inner, outer, bottom, top;
    bool seam=false;
};

float slope(float before,float after) {
    return before*after>0 ? 2*before*after/(before+after) : 0;
}

// Shape-preserving Hermite curves keep the arch and saddle minima at their
// authored stations, even across the very short lip returns.
WraithSection interpolate(std::span<const WraithSection> keys,int i,float t) {
    const WraithSection& a=keys[i];
    const WraithSection& b=keys[i+1];
    const float dx=b.x-a.x;
    auto ordinate=[&](float WraithSection::*field) {
        const float delta=(b.*field-a.*field)/dx;
        float m=delta,n=delta;
        if(i>0) {
            const WraithSection& p=keys[i-1];
            m=slope((a.*field-p.*field)/(a.x-p.x),delta);
        }
        if(i+2<static_cast<int>(keys.size())) {
            const WraithSection& q=keys[i+2];
            n=slope(delta,(q.*field-b.*field)/(q.x-b.x));
        }
        return lerp(a.*field,b.*field,t*t*(3-2*t))+dx*t*(1-t)*((1-t)*m-t*n);
    };
    return {lerp(a.x,b.x,t),ordinate(&WraithSection::inner),ordinate(&WraithSection::outer),
            ordinate(&WraithSection::bottom),ordinate(&WraithSection::top)};
}

std::vector<WraithSection> sample(std::span<const WraithSection> keys) {
    std::vector<WraithSection> rings;
    for(int i=0;i+1<static_cast<int>(keys.size());++i) {
        const float span=keys[i+1].x-keys[i].x;
        const int count=std::max(span<.012f ? 1 : 3,static_cast<int>(std::ceil(span/.031f)));
        auto append=[&](auto&& self,float t0,float t1,const WraithSection& a,const WraithSection& b) -> void {
            const float mid=(t0+t1)*.5f;
            const auto m=interpolate(keys,i,mid);
            const float dy=std::max(std::abs(m.inner-(a.inner+b.inner)*.5f),
                                    std::abs(m.outer-(a.outer+b.outer)*.5f));
            const float dz=std::max(std::abs(m.bottom-(a.bottom+b.bottom)*.5f),
                                    std::abs(m.top-(a.top+b.top)*.5f));
            if(dy*dy+dz*dz>.002f*.002f && b.x-a.x>.006f) {
                self(self,t0,mid,a,m);
                self(self,mid,t1,m,b);
            } else {
                rings.push_back(a);
            }
        };
        auto a=keys[i];
        for(int j=1;j<=count;++j) {
            const auto b=interpolate(keys,i,float(j)/count);
            append(append,float(j-1)/count,float(j)/count,a,b);
            a=b;
        }
    }
    rings.push_back(keys.back());
    return rings;
}

V3 point(const WraithSection& ring,V2 p,float side) {
    return {ring.x,side*lerp(ring.inner,ring.outer,p.x),lerp(ring.bottom,ring.top,p.y)};
}

void skin(Geo g,std::span<const WraithSection> rings,std::span<const V2> profile,
          Mat mat,float side=1,bool closeStart=true,bool closeEnd=true) {
    const int count=static_cast<int>(profile.size());
    const int last=static_cast<int>(rings.size())-1;
    auto triangle=[&](unsigned a,unsigned b,unsigned c) {
        if(side>0) g.face(a,b,c);
        else g.face(a,c,b);
    };
    auto at=[&](int i,int j) {return point(rings[i],profile[j%count],side);};
    std::vector<float> u(count+1);
    for(int i=0;i<=last;++i) {
        float v=0;
        for(int j=0;j<=count;++j) {
            const V3 p=at(i,j);
            const V3 before=at(i,(j+count-1)%count);
            if(j) v+=len(p-before);
            if(i) u[j]+=len(p-at(i-1,j));
            const V3 across=unit(p-before)+unit(at(i,j+1)-p);
            const V3 along=unit(p-at(std::max(0,i-1),j))+unit(at(std::min(last,i+1),j)-p);
            const V3 normal=unit(cross(across,along)*side);
            const auto k=g.vertex(p,normal,{u[j],v},mat);
            if(i && j) {
                triangle(k-count-2,k-count-1,k);
                triangle(k-count-2,k,k-1);
            }
        }
    }
    for(int i : {0,last}) {
        if(i==0 ? !closeStart : !closeEnd) continue;
        const V3 normal{i==0 ? -1.f : 1.f,0,0};
        auto endVertex=[&](V3 p){return g.vertex(p,normal,{p.y,p.z},mat);};
        const auto center=endVertex(point(rings[i],{.5f,.5f},side));
        for(int j=0;j<count;++j) endVertex(at(i,j));
        for(int j=0;j<count;++j) {
            const auto a=center+1+j,b=center+1+(j+1)%count;
            if(i==0) triangle(center,b,a);
            else triangle(center,a,b);
        }
    }
}

void tailVents(Geo g,float side,std::span<const WraithSection> panels) {
    // Follow the crown through the wheel arch. Keep each vent on its
    // own spar so daylight still passes through the center of the tail.
    std::vector<WraithSection> recess,rim;
    for(const auto& r : panels) {
        if(r.x<-.993f || r.x>-.614f) continue;
        const float flare=smooth(-.993f,-.906f,r.x)*smooth(-.614f,-.740f,r.x);
        const float y=lerp(r.inner,r.outer,.31f);
        const float width=.006f+.021f*flare;
        const float top=r.top+.002f+.003f*flare;
        recess.push_back({r.x,y-width,y+width,r.top-.015f,top});
        rim.push_back({r.x,y+width-.004f,y+width+.001f,r.top-.009f,top+.0015f});
    }
    skin(g,recess,chamfer,joint,side);
    rim.front().x+=.006f;
    rim.back().x-=.006f;
    skin(g,rim,chamfer,machined,side);
    auto section=[&](float x) {
        auto next=std::lower_bound(recess.begin(),recess.end(),x,
            [](const WraithSection& r,float station){return r.x<station;});
        const auto& a=*(next-1);
        const float t=(x-a.x)/(next->x-a.x);
        return WraithSection{x,lerp(a.inner,next->inner,t)+.002f,lerp(a.outer,next->outer,t)-.005f,
                             lerp(a.bottom,next->bottom,t),lerp(a.top,next->top,t)};
    };
    // Leave a dark slot under each trailing edge. The taller folded
    // lips catch light from behind as the spars roll over the wheel.
    for(int i=0;i<6;++i) {
        const auto a=section(-.935f+.043f*i);
        const auto b=section(a.x+.033f);
        const WraithSection vane[]{
            {a.x,a.inner+.003f,a.outer-.003f,a.top+.007f,a.top+.011f},
            {a.x+.005f,a.inner,a.outer,a.top+.005f,a.top+.013f},
            {b.x,b.inner,b.outer,b.top-.005f,b.top+.001f}
        };
        skin(g,vane,chamfer,wraithGraphite,side);
        const V3 inner{a.x,side*(a.inner+.003f),a.top+.011f};
        const V3 outer{a.x,side*(a.outer-.003f),a.top+.011f};
        g.beam(inner,outer,.004f,.003f,i==0 ? bronze : machined);
    }
}

void spar(Geo g,float side,Mat titanium) {
    // A single cut line runs from each taillight up over the rear tread,
    // through the knee scallop and out to the cantilevered headlamp brow.
    constexpr WraithSection shell[]{
        {-1.047f,.073f,.132f,.722f,.870f},
        {-1.042f,.071f,.136f,.719f,.873f},
        {-.993f,.060f,.149f,.722f,.882f},
        {-.897f,.048f,.163f,.758f,.894f},
        {-.815f,.045f,.168f,.772f,.898f},
        {-.722f,.045f,.169f,.759f,.882f},
        {-.614f,.045f,.165f,.711f,.844f},
        {-.530f,.045f,.157f,.659f,.790f},
        {-.395f,.045f,.147f,.615f,.742f,true},
        {-.240f,.045f,.138f,.585f,.714f},
        {-.122f,.045f,.123f,.571f,.718f},
        {-.038f,.045f,.117f,.568f,.768f},
        {.087f,.045f,.146f,.565f,.860f},
        {.213f,.045f,.188f,.575f,.922f},
        {.348f,.045f,.216f,.600f,.948f},
        {.456f,.045f,.218f,.628f,.957f},
        {.553f,.045f,.208f,.667f,.944f,true},
        {.657f,.045f,.195f,.702f,.922f},
        {.815f,.045f,.169f,.729f,.888f},
        {.900f,.046f,.143f,.719f,.867f},
        {.916f,.052f,.134f,.721f,.854f}
    };
    const auto panels=sample(shell);
    // Cut a recessed 3 mm seal with a rolled edge on each side.
    std::vector<WraithSection> panel;
    bool first=true;
    for(const WraithSection& r : panels) {
        if(!r.seam) {
            panel.push_back(r);
            continue;
        }
        const WraithSection a{r.x-.0015f,r.inner+.002f,r.outer-.002f,r.bottom+.002f,r.top-.002f};
        const WraithSection b{r.x+.0015f,a.inner,a.outer,a.bottom,a.top};
        panel.push_back({r.x-.0035f,r.inner,r.outer,r.bottom,r.top});
        panel.push_back(a);
        skin(g,panel,sparProfile,titanium,side,first,false);
        const WraithSection seal[]{a,b};
        skin(g,seal,sparProfile,joint,side,false,false);
        panel={b,{r.x+.0035f,r.inner,r.outer,r.bottom,r.top}};
        first=false;
    }
    skin(g,panel,sparProfile,titanium,side,first,true);
    tailVents(g,side,panels);

    // The light guide sits on a dark reveal spanning both panel joints.
    std::vector<WraithSection> reveal,guide;
    for(const WraithSection& p : panels) {
        const float z=lerp(p.bottom,p.top,.54f);
        const float h=.003f+.009f*smooth(-1.047f,-.85f,p.x)*smooth(.916f,.75f,p.x);
        const bool end=p.x==panels.front().x || p.x==panels.back().x;
        reveal.push_back({p.x,p.outer-.007f,p.outer+(end ? -.002f : .002f),z-h,z+h});
        const float r=.001f+.0025f*smooth(-.966f,-.47f,p.x)*smooth(.9f,.7f,p.x);
        if(p.x>=-.966f && p.x<=.9f)
            guide.push_back({p.x,p.outer+.001f,p.outer+.0035f,z-r,z+r});
    }
    skin(g,reveal,chamfer,joint,side,false,false);
    skin(g,guide,chamfer,cyan,side);
}

// Recessed ram-air throat and swept outer knife. The fins bridge the
// gap between the spar and the return, leaving the trailing end open.
void scoop(Geo g,float side,Mat titanium) {
    constexpr WraithSection throat[]{
        {.218f,.163f,.177f,.816f,.838f},
        {.322f,.187f,.216f,.832f,.870f},
        {.431f,.189f,.228f,.831f,.891f},
        {.529f,.183f,.221f,.823f,.888f},
        {.625f,.165f,.203f,.815f,.860f},
        {.721f,.140f,.176f,.812f,.829f}
    };
    skin(g,sample(throat),chamfer,joint,side);
    constexpr WraithSection blade[]{
        {.224f,.160f,.180f,.823f,.837f},
        {.325f,.190f,.228f,.854f,.871f},
        {.483f,.176f,.251f,.878f,.909f},
        {.587f,.168f,.242f,.865f,.899f},
        {.689f,.149f,.221f,.835f,.866f},
        {.764f,.144f,.187f,.805f,.829f},
        {.815f,.132f,.167f,.801f,.810f}
    };
    const auto foil=sample(blade);
    skin(g,foil,sparProfile,titanium,side);
    std::vector<WraithSection> fillet;
    for(const auto& r:foil) {
        const float z=lerp(r.bottom,r.top,.37f);
        const float h=(r.top-r.bottom)*.11f;
        fillet.push_back({r.x,r.outer-.006f,r.outer+.001f,z-h,z+h});
    }
    skin(g,fillet,chamfer,cyan,side);
    for(int i=0;i<4;++i) {
        const float x=.414f+.043f*i;
        const float y=.231f-.002f*i;
        const V3 a{x,side*y,.837f-.003f*i};
        const V3 b{x+.036f,side*(y+.009f),.893f-.004f*i};
        g.beam(a,b,.024f,.010f,wraithGraphite);
        const V3 edge{0,side*.012f,0};
        g.tube(a+edge,b+edge,.002f,machined,6,false);
    }
}

void saddle(Geo g) {
    constexpr WraithSection pan[]{
        {-.550f,-.105f,.105f,.707f,.777f},
        {-.458f,-.146f,.146f,.666f,.770f},
        {-.292f,-.137f,.137f,.640f,.736f},
        {-.176f,-.119f,.119f,.639f,.728f},
        {-.039f,-.090f,.090f,.657f,.770f},
        {.066f,-.066f,.066f,.731f,.804f}
    };
    skin(g,sample(pan),oval,carbon);
    constexpr WraithSection cushion[]{
        {-.528f,-.066f,.066f,.761f,.791f},
        {-.503f,-.104f,.104f,.751f,.822f},
        {-.460f,-.131f,.131f,.735f,.827f},
        {-.404f,-.148f,.148f,.719f,.810f},
        {-.310f,-.140f,.140f,.704f,.770f},
        {-.218f,-.124f,.124f,.698f,.760f},
        {-.141f,-.105f,.105f,.704f,.762f},
        {-.043f,-.079f,.079f,.739f,.789f},
        {.020f,-.062f,.062f,.773f,.820f},
        {.049f,-.046f,.046f,.801f,.817f}
    };
    const auto seat=sample(cushion);
    skin(g,seat,oval,{0x28272a,.71f,.02f});
    for(float side : {-1.f,1.f}) {
        std::vector<WraithSection> welt;
        for(const WraithSection& r : seat) {
            const float z=lerp(r.bottom,r.top,.70f);
            welt.push_back({r.x,r.outer-.003f,r.outer+.001f,z-.0018f,z+.0018f});
        }
        skin(g,welt,chamfer,{0x875f45,.58f},side);
    }
}

void battery(Geo g) {
    constexpr WraithSection pack[]{
        {-.417f,-.064f,.064f,.317f,.425f},
        {-.380f,-.096f,.096f,.237f,.463f},
        {-.302f,-.118f,.118f,.191f,.482f},
        {-.175f,-.126f,.126f,.173f,.493f},
        {.151f,-.126f,.126f,.173f,.518f},
        {.323f,-.120f,.120f,.195f,.540f},
        {.418f,-.095f,.095f,.252f,.536f},
        {.449f,-.071f,.071f,.307f,.507f}
    };
    skin(g,sample(pack),oval,carbon);
    // The bottom plate rises at both ends, protecting the pack while
    // leaving the outer edges clear of the road at full lean.
    constexpr WraithSection boat[]{
        {-.422f,-.066f,.066f,.279f,.317f},
        {-.363f,-.124f,.124f,.204f,.270f},
        {-.249f,-.146f,.146f,.163f,.244f},
        {-.080f,-.154f,.154f,.149f,.229f},
        {.148f,-.154f,.154f,.149f,.239f},
        {.319f,-.145f,.145f,.177f,.264f},
        {.438f,-.109f,.109f,.240f,.321f},
        {.461f,-.072f,.072f,.292f,.357f}
    };
    skin(g,sample(boat),oval,wraithGraphite);

    // Tapered fins ascend in pairs, with open channels between adjacent cells.
    for(float side : {-1.f,1.f}) {
        for(int i=0;i<22;++i) {
            const float x=-.268f+.029f*i;
            const float taper=1-smooth(.18f,.36f,std::abs(x-.04f));
            const float low=.212f+.037f*(1-taper);
            const float high=.455f+.075f*x+.016f*taper;
            const float edge=.145f+.016f*taper;
            const Geo fin=g.local({x,0,low},0,radians(99));
            const WraithSection finRings[]{
                {0,.095f,edge-.01f,-.005f,.005f},
                {.042f,.098f,edge,-.007f,.007f},
                {high-low-.027f,.099f,edge,-.006f,.006f},
                {high-low,.086f,edge-.018f,-.003f,.003f}
            };
            skin(fin,finRings,chamfer,i%2 ? wraithGraphite : steel(0x67655f,.41f),side);
        }
    }

    constexpr WraithSection bridge[]{
        {-.386f,-.070f,.070f,.427f,.636f},
        {-.313f,-.084f,.084f,.399f,.659f},
        {-.173f,-.068f,.068f,.437f,.662f},
        {.060f,-.060f,.060f,.468f,.714f},
        {.269f,-.081f,.081f,.466f,.770f},
        {.422f,-.086f,.086f,.452f,.805f},
        {.521f,-.073f,.073f,.586f,.850f},
        {.594f,-.065f,.065f,.686f,.844f}
    };
    skin(g,sample(bridge),oval,joint);
}

// The central slot exposes the fins of the onboard charger, then opens
// completely ahead of the steering head.
void charger(Geo g) {
    constexpr WraithSection housing[]{
        {.014f,-.061f,.061f,.680f,.757f},
        {.082f,-.064f,.064f,.682f,.798f},
        {.215f,-.062f,.062f,.724f,.851f},
        {.360f,-.061f,.061f,.755f,.876f},
        {.465f,-.058f,.058f,.814f,.889f}
    };
    skin(g,sample(housing),oval,wraithGraphite);
    for(int i=0;i<13;++i) {
        const float x=.112f+.021f*i;
        const float z=.838f+.188f*(x-.112f)-.35f*(x-.3f)*(x-.3f);
        const WraithSection vane[]{
            {x-.012f,-.049f,.049f,z-.036f,z-.025f},
            {x,-.049f,.049f,z-.018f,z},
            {x+.004f,-.049f,.049f,z-.015f,z+.001f}
        };
        skin(g,vane,chamfer,i==0 ? bronze : carbon);
    }
    const V3 axis=unit(V3{-.062f,0,.173f});
    const V3 head{.587f,0,.802f};
    g.tube(head-.035f*axis,head+.164f*axis,.052f,wraithGraphite,24);
    g.tube(head+.125f*axis,head+.139f*axis,.056f,bronze,24);
    g.tube(head-.019f*axis,head+.010f*axis,.058f,machined,24);
}

// Turn the lip back into the bearing bore. The recess and the hex drive
// share a single rim so no stacked disc faces flash under a moving light.
void pivotBearing(Geo g,V3 center,float side,float radius,float depth=.048f) {
    const V3 axis{0,side,0};
    const int sides=radius>.029f ? 24 : 12;
    const float relief=std::min(.011f,radius*.34f);
    g.tube(center-depth*axis,center,radius,wraithGraphite,sides);
    V2 prev{radius,0};
    auto bevel=[&](float r,float h,Mat mat) {
        const V2 next{r*radius,h*relief};
        const V2 n=unit(right(prev-next));
        for(int j=0;j<=sides;++j) {
            const V2 d=dir(j==sides ? 0 : Tau*j/sides);
            const V3 radial{d.x,0,-side*d.y};
            const V3 normal=radial*n.x+axis*n.y;
            const float u=float(j)/sides;
            const auto k=g.vertex(center+radial*prev.x+axis*prev.y,normal,{u,0},mat);
            g.vertex(center+radial*next.x+axis*next.y,normal,{u,1},mat);
            if(j) {
                g.face(k-2,k,k+1);
                g.face(k-2,k+1,k-1);
            }
        }
        prev=next;
    };
    bevel(.91f,.46f,machined);
    bevel(.82f,.46f,wraithGraphite);
    bevel(.74f,.82f,bronze);
    bevel(.61f,.82f,machined);
    bevel(.57f,.16f,joint);
    bevel(.33f,.16f,joint);
    const V3 hub=center+axis*prev.y;
    g.cone(center-.001f*axis,hub+.52f*relief*axis,.43f*radius,.37f*radius,bronze,6);
    g.tube(hub+.40f*relief*axis,hub+.61f*relief*axis,.20f*radius,joint,6);
}

void brace(Geo g,V3 base,V3 tip,float radius) {
    const V3 delta=tip-base;
    const float length=len(delta);
    Geo link=g.local(base,heading(delta.xy()),std::atan2(delta.z,len(delta.xy())));
    const WraithSection web[]{
        {0,-radius,radius,-radius,radius},
        {length*.18f,-.72f*radius,.72f*radius,-.81f*radius,.81f*radius},
        {length*.67f,-.53f*radius,.53f*radius,-.65f*radius,.65f*radius},
        {length,-radius,radius,-radius,radius}
    };
    skin(link,sample(web),chamfer,carbon);
    for(float x : {length*.14f,length*.87f})
        link.tube({x-.006f,0,0},{x+.006f,0,0},radius*1.04f,wraithGraphite,12);
}

// The long axis of each socket is local Y. Local X points away from the bike.
// Return the polished lip into the reflector well and leave the face plane
// free for the independently switched core.
void socket(Geo g,float faceX,V2 a,V2 b,float width,Mat lens) {
    const V3 x{faceX<0 ? -1.f : 1.f,0,0};
    const V3 y=unit(V3{0,b.x-a.x,b.y-a.y});
    const V3 origin{faceX,(a.x+b.x)*.5f,(a.y+b.y)*.5f};
    Geo lamp=g.local(Frame{origin,x,y,cross(x,y)});
    const float h=len(b-a)*.5f,w=width*.5f;
    auto ring=[&](float depth,float offset) {
        const float r=.21f*width+.45f*offset;
        const float u=h+offset,v=w+offset;
        return std::array<V3,8>{{{depth,-u,-v+r},{depth,-u+r,-v},{depth,u-r,-v},
                                {depth,u,-v+r},{depth,u,v-r},{depth,u-r,v},
                                {depth,-u+r,v},{depth,-u,v-r}}};
    };
    auto prev=ring(-.027f,.012f);
    auto band=[&](float depth,float offset,Mat m) {
        const auto next=ring(depth,offset);
        for(std::size_t i=0;i<next.size();++i) {
            const auto j=(i+1)%next.size();
            lamp.quad(prev[i],prev[j],next[j],next[i],m);
        }
        prev=next;
    };
    band(-.005f,.010f,wraithGraphite);
    band(-.001f,.007f,machined);
    band(-.001f,.004f,joint);
    band(-.007f,.001f,steel(0x515960,.18f));
    band(0,0,lens);
    for(int j=1;j<7;++j) lamp.tri(prev[0],prev[j],prev[j+1],lens);
}

// The exterior sees the back of the instrument pod. Its two stays land
// on the spars, leaving the air channel above the headlamp open.
void instrumentPod(Geo g,Mat titanium) {
    Geo pod=g.local({.674f,0,1.050f},0,-.394f);
    constexpr WraithSection casework[]{
        {0,-.115f,.115f,-.049f,.027f},
        {.005f,-.123f,.123f,-.056f,.031f},
        {.022f,-.126f,.126f,-.057f,.031f},
        {.045f,-.117f,.117f,-.053f,.027f},
        {.076f,-.092f,.092f,-.046f,.020f},
        {.098f,-.067f,.067f,-.038f,.014f},
        {.103f,-.061f,.061f,-.035f,.010f}
    };
    skin(pod,casework,oval,wraithGraphite);
    constexpr WraithSection screen[]{
        {-.005f,-.106f,.106f,-.041f,.019f},
        {-.003f,-.109f,.109f,-.044f,.022f},
        {.002f,-.111f,.111f,-.045f,.023f}
    };
    skin(pod,screen,chamfer,glass(0x112c31),1,true,false);
    constexpr WraithSection hood[]{
        {-.008f,-.108f,.108f,.021f,.025f},
        {-.004f,-.116f,.116f,.020f,.029f},
        {.006f,-.123f,.123f,.017f,.034f},
        {.023f,-.124f,.124f,.012f,.035f},
        {.056f,-.105f,.105f,.009f,.030f},
        {.086f,-.071f,.071f,.008f,.021f},
        {.097f,-.054f,.054f,.006f,.014f}
    };
    skin(pod,hood,chamfer,titanium);
    socket(pod,.111f,{-.038f,-.013f},{.038f,-.013f},.020f,glass(0x0b222e));
    for(float side : {-1.f,1.f}) {
        const V3 lens{.111f,.024f*side,-.013f};
        pod.tube(lens-V3{.002f,0,0},lens+V3{.002f,0,0},.008f,bronze,14);
        pod.tube(lens+V3{.001f,0,0},lens+V3{.003f,0,0},.005f,glass(0x276080),12);
        constexpr WraithSection stay[]{
            {.600f,.089f,.114f,.905f,.929f},
            {.620f,.079f,.124f,.898f,.980f},
            {.653f,.073f,.123f,.905f,1.018f},
            {.686f,.069f,.118f,.918f,1.022f},
            {.731f,.065f,.105f,.892f,.983f},
            {.770f,.060f,.093f,.881f,.925f},
            {.788f,.056f,.084f,.871f,.900f}
        };
        skin(g,stay,chamfer,carbon,side);
        const V3 anchor{.657f,side*.126f,.980f};
        pivotBearing(g,anchor,side,.024f,.028f);
        const V3 toe{.758f,side*.094f,.891f};
        const V3 axis=unit(anchor-toe);
        g.cone(anchor-.011f*axis,toe,.010f,.016f,machined,12,false);
        g.cone(toe-.027f*axis,toe+.027f*axis,.023f,.019f,bronze,12);
        g.tube(toe+.019f*axis,toe+.025f*axis,.0205f,joint,12,false);
        const V3 gland{.529f,side*.145f,.937f};
        const V3 cable=unit(V3{.01f,side*.138f,.142f});
        g.tube(gland-.022f*cable,gland+.011f*cable,.016f,wraithGraphite,12);
        g.cone(gland+.009f*cable,gland+.018f*cable,.014f,.009f,bronze,12);
    }
}

// The controls and fingers are part of the rider. Sweep the guard below
// the lever tips, then fold its outer end back to the bar-end weight.
void handGuard(Geo g,float side,Mat titanium) {
    const V3 hinge{.516f,side*.173f,1.030f};
    const V3 root{.597f,side*.212f,1.012f};
    const V3 end{.431f,side*.389f,1.016f};
    g.cone(hinge,root,.018f,.012f,machined,12,false);
    const V3 out{0,side,0};
    auto fastener=[&](V3 p,float radius,float depth) {
        g.cone(p-out*depth,p,radius,radius*.88f,wraithGraphite,10);
        g.cone(p,p+out*.004f,radius*.77f,radius*.65f,machined,10);
        g.tube(p+out*.004f,p+out*.005f,radius*.33f,joint,6);
    };
    fastener(hinge+out*.016f,.024f,.032f);
    fastener(end,.020f,.011f);
    constexpr WraithSection returnArm[]{
        {.431f,.379f,.391f,1.005f,1.028f},
        {.459f,.377f,.392f,1.001f,1.022f},
        {.505f,.375f,.387f,.993f,1.015f},
        {.526f,.373f,.383f,.994f,1.010f},
        {.542f,.373f,.379f,.996f,1.007f}
    };
    skin(g,returnArm,chamfer,wraithGraphite,side,false,false);
    const Geo wing=g.local(Frame{{},{0,side,0},{-side,0,0},Up});
    constexpr WraithSection blade[]{
        {.198f,.592f,.602f,1.005f,1.017f},
        {.210f,.582f,.619f,.992f,1.027f},
        {.232f,.579f,.626f,.979f,1.033f},
        {.262f,.576f,.625f,.976f,1.034f},
        {.295f,.568f,.612f,.977f,1.032f},
        {.339f,.552f,.588f,.981f,1.025f},
        {.367f,.533f,.567f,.985f,1.019f},
        {.381f,.524f,.553f,.989f,1.014f},
        {.389f,.522f,.540f,.994f,1.010f}
    };
    skin(wing,blade,sparProfile,titanium,-side);
    constexpr WraithSection lip[]{
        {.212f,.593f,.610f,.991f,1.000f},
        {.234f,.581f,.609f,.975f,.991f},
        {.263f,.575f,.604f,.968f,.986f},
        {.296f,.567f,.594f,.968f,.986f},
        {.337f,.551f,.574f,.976f,.990f},
        {.370f,.531f,.552f,.981f,.995f},
        {.384f,.521f,.541f,.987f,1.001f}
    };
    skin(wing,lip,chamfer,wraithGraphite,-side);
    Geo inset=g.local({.626f,side*.259f,1.006f},side*.16f);
    socket(inset,.006f,{-.027f,0},{.027f,0},.012f,glass(0x193944));
    for(int i=-1;i<=1;++i) {
        const float y=i*.016f;
        inset.box({.006f,y,0},{.002f,.012f,.008f},cyan);
    }
}

void optics(Geo g) {
    // Only the brake cassette spans the gap between the two trailing edges.
    constexpr WraithSection cassette[]{
        {-1.054f,-.086f,.086f,.751f,.795f},
        {-1.039f,-.101f,.101f,.743f,.799f},
        {-1.004f,-.102f,.102f,.744f,.788f},
        {-.984f,-.084f,.084f,.754f,.781f}
    };
    skin(g,cassette,oval,carbon);
    socket(g,-1.065f,{-.066f,.773f},{.066f,.773f},.026f,glass(0x57111a));

    constexpr WraithSection mask[]{
        {.831f,-.090f,.090f,.748f,.847f},
        {.878f,-.127f,.127f,.733f,.855f},
        {.914f,-.131f,.131f,.728f,.848f},
        {.923f,-.125f,.125f,.737f,.839f}
    };
    skin(g,mask,oval,joint);
    // Sink the lamp cooler into the mask. The blades climb back between
    // the spars, leaving the steering channel behind the mask clear.
    for(int i=0;i<3;++i) {
        const float x=.931f-.012f*i, z=.832f+.017f*i;
        const float w=.059f-.009f*i;
        const WraithSection fin[]{
            {x-.025f,-w+.006f,w-.006f,z-.017f,z-.009f},
            {x-.004f,-w,w,z-.008f,z+.002f},
            {x,-w+.003f,w-.003f,z-.006f,z}
        };
        skin(g,fin,chamfer,wraithGraphite);
        g.beam({x,-w+.004f,z},{x,w-.004f,z},.004f,.003f,i==0 ? bronze : machined);
    }
    socket(g,.935f,{-.055f,.783f},{.055f,.783f},.056f,glass(0x0c1c28));
    // Two square-cut projectors share the central window between the cyan rails.
    g.beam({.937f,-.042f,.807f},{.937f,.042f,.807f},.005f,.004f,lit(0xb5efff,2.2f));
    for(float side : {-1.f,1.f}) {
        const V3 center{.935f,side*.026f,.783f};
        const auto rim=[&](float depth,float w,float h) {
            std::array<V3,12> points;
            for(int i=0;i<12;++i) {
                const V2 d=dir(Tau*i/12);
                points[i]=center+V3{depth,w*d.x*(1+.42f*d.y*d.y),h*d.y*(1+.42f*d.x*d.x)};
            }
            return points;
        };
        auto edge=rim(-.002f,.024f,.020f);
        const auto step=[&](float depth,float w,float h,Mat m) {
            const auto next=rim(depth,w,h);
            for(int i=0;i<12;++i) {
                const int j=(i+1)%12;
                g.quad(edge[i],edge[j],next[j],next[i],m);
            }
            edge=next;
        };
        step(.009f,.023f,.019f,wraithGraphite);
        step(.011f,.020f,.016f,machined);
        step(.006f,.017f,.013f,glass(0x315069));
        step(.014f,.013f,.010f,lit(0x92e3ff,1.7f));
        for(int i=0;i<12;++i)
            g.tri(edge[i],edge[(i+1)%12],center+V3{.018f,0,0},lit(0xf2fbff,7.f));
        socket(g,.935f,{side*.084f,.747f},{side*.106f,.827f},.019f,glass(0x237182));
        socket(g,-1.065f,{side*.101f,.740f},{side*.101f,.850f},.021f,lit(0xff2416,3));
    }
}

void coolantRail(Geo g,float side) {
    // The header follows the tops of the cooling plates. The short feed
    // bends down inboard of the front brace, behind the lower fairing.
    constexpr WraithSection header[]{
        {-.092f,.118f,.146f,.458f,.481f},
        {-.068f,.110f,.158f,.448f,.492f},
        {.074f,.108f,.166f,.459f,.505f},
        {.240f,.102f,.164f,.471f,.516f},
        {.287f,.098f,.159f,.470f,.513f},
        {.312f,.093f,.141f,.478f,.500f}
    };
    skin(g,header,chamfer,wraithGraphite,side);
    const V3 pipe[]{
        {-.082f,side*.126f,.474f},{-.044f,side*.159f,.478f},
        {.073f,side*.164f,.487f},{.245f,side*.162f,.500f},
        {.278f,side*.158f,.499f},{.304f,side*.152f,.485f},
        {.316f,side*.151f,.455f},{.323f,side*.149f,.367f},
        {.338f,side*.138f,.293f},{.347f,side*.122f,.254f}
    };
    // Share the section at each bend, with local Y kept across the bike.
    constexpr int facets=12;
    for(std::size_t i=0;i<std::size(pipe);++i) {
        const V3 p=pipe[i];
        const V3 before=i ? unit(p-pipe[i-1]) : V3{};
        const V3 after=i+1<std::size(pipe) ? unit(pipe[i+1]-p) : V3{};
        const V3 axis=unit(before+after);
        const V3 z=unit(cross(axis,V3{0,1,0}));
        const V3 y=cross(z,axis);
        for(int j=0;j<=facets;++j) {
            const V2 d=dir(j==facets ? 0 : Tau*j/facets);
            const V3 n=y*d.x+z*d.y;
            const auto k=g.vertex(p+n*.009f,n,{float(i),float(j)/facets},bronze);
            if(i && j) {
                g.face(k-facets-2,k-facets-1,k);
                g.face(k-facets-2,k,k-1);
            }
        }
    }
    for(int i : {1,3,6}) {
        const V3 p=pipe[i],axis=unit(pipe[i+1]-pipe[i-1]);
        g.tube(p-.011f*axis,p+.011f*axis,.014f,joint,12);
        g.tube(p-.006f*axis,p+.006f*axis,.015f,machined,12);
    }
}

void frameLinks(Geo g,float side,Mat titanium) {
    // Continuous hollow-sided cradle. The two diagonals meet the spine above
    // the pack and leave an open triangular throat under each knee scallop.
    const V3 pivot{-.365f,side*.143f,.372f};
    const V3 seatBoss{-.319f,side*.113f,.614f};
    const V3 lug{-.120f,side*.127f,.499f};
    const V3 headBoss{.391f,side*.148f,.608f};
    const V3 nose{.368f,side*.133f,.326f};
    brace(g,pivot,seatBoss,.040f);
    brace(g,pivot,lug,.034f);
    brace(g,seatBoss,lug,.028f);
    brace(g,lug,headBoss,.027f);
    brace(g,nose,headBoss,.038f);
    const V3 crown{.587f,side*.096f,.802f};
    brace(g,headBoss,crown,.029f);
    const V3 axis=unit(V3{-.062f,0,.173f});
    g.tube(crown-.037f*axis,crown+.090f*axis,.038f,wraithGraphite,16);
    g.tube(crown-.040f*axis,crown-.025f*axis,.041f,bronze,16);
    pivotBearing(g,pivot+V3{0,.042f*side,0},side,.059f);
    pivotBearing(g,lug+V3{0,.030f*side,0},side,.032f);
    pivotBearing(g,nose+V3{0,.039f*side,0},side,.034f);
    pivotBearing(g,headBoss+V3{0,.042f*side,0},side,.031f);

    constexpr WraithSection fairing[]{
        {-.418f,.082f,.118f,.269f,.302f},
        {-.416f,.080f,.120f,.267f,.304f},
        {-.356f,.104f,.153f,.210f,.287f},
        {-.211f,.109f,.168f,.171f,.263f},
        {-.040f,.116f,.171f,.167f,.247f},
        {.190f,.113f,.172f,.172f,.265f},
        {.341f,.094f,.167f,.205f,.310f},
        {.419f,.088f,.150f,.247f,.407f},
        {.453f,.074f,.133f,.302f,.443f},
        {.469f,.057f,.113f,.395f,.450f},
        {.471f,.058f,.111f,.398f,.448f}
    };
    const auto keel=sample(fairing);
    skin(g,keel,sparProfile,titanium,side);
    std::vector<WraithSection> lip,light;
    for(const auto& r:keel) {
        const float z=lerp(r.bottom,r.top,.39f);
        const float half=.12f*(r.top-r.bottom);
        lip.push_back({r.x,r.outer-.018f,r.outer+.002f,z-half,z+half});
        if(r.x>-.356f && r.x<.453f) {
            const float h=.001f+.0019f*smooth(-.356f,-.113f,r.x)*smooth(.453f,.37f,r.x);
            light.push_back({r.x,r.outer+.001f,r.outer+.003f,z-h,z+h});
        }
    }
    skin(g,lip,chamfer,wraithGraphite,side);
    skin(g,light,chamfer,cyan,side);
}

void mudguard(Geo g, const Spec& s) {
    constexpr V3 axle{0,1,0};
    constexpr int steps = 24, strips = 10;
    const Mat titanium{s.color,.29f,.74f,0,Surface::Paint};
    // A rounded crown tapers into a short nose and a longer rear skirt.
    auto point = [&](int i, int j, float thickness) {
        const float t = float(i) / steps, v = 2.f*j/strips - 1;
        const float a = lerp(-1.21f + .14f*v*v, 1.27f - .29f*v*v, t);
        const float b = v * lerp(1.34f, .90f, t);
        const V3 radial{std::sin(a),0,std::cos(a)};
        const V3 normal = std::cos(b)*radial + std::sin(b)*axle;
        return std::pair{(s.frontRadius-.060f)*radial + (.075f+thickness)*normal, normal};
    };
    // The dark keel separates the two painted shoulders.
    auto panel=[&](int from,int to,Mat mat,bool top) {
        const auto first = static_cast<std::uint32_t>(g.mesh.vertices.size());
        for (int i = 0; i <= steps; ++i) {
            for (int j = from; j <= to; ++j) {
                const auto [p,n] = point(i, j, top ? .005f : 0.f);
                g.vertex(p, top ? n : -n, {float(i)/steps,float(j)/strips}, mat);
                if (!i || j==from) continue;
                const auto d = first + i*(to-from+1) + j-from, a = d - (to-from) - 2;
                const auto b = top ? d-1 : a+1, c = top ? a+1 : d-1;
                g.face(a,b,d);
                g.face(a,d,c);
            }
        }
    };
    panel(0,4,titanium,true);
    panel(4,6,carbon,true);
    panel(6,strips,titanium,true);
    panel(0,strips,joint,false);
    auto rim = [&](int i, int j, int u, int v) {
        g.quad(point(i,j,0).first, point(u,v,0).first,
               point(u,v,.005f).first, point(i,j,.005f).first, wraithGraphite);
    };
    for (int i = 0; i < steps; ++i) {
        rim(i,0,i+1,0);
        rim(i+1,strips,i,strips);
    }
    for (int j = 0; j < strips; ++j) {
        rim(steps,j,steps,j+1);
        rim(0,j+1,0,j);
    }
}

constexpr V3 forkShoulder(float side) {
    return {-.144f,side*.108f,.257f};
}

V3 rearPin(float side,float branch) {
    return {.180f,side*.138f,.068f*branch};
}

// The fork and swingarm end in pairs of rollers straddling the brake
// track. Neither the mounting pins nor their cheeks cross the open bore.
void roller(Geo g,V3 pin,float side,bool front) {
    const bool disc=front ? side<0 : side>0;
    const bool caliper=disc && (front ? pin.z<.1f : pin.z>0);
    const float y=(front ? .030f : .041f)+(disc ? .029f : 0.f)+(caliper ? .015f : 0.f);
    const V3 out{0,side,0},base{pin.x,side*y,pin.z};
    g.tube(base,pin+out*.019f,.020f,wraithGraphite,12,false);
    g.cone(pin+out*.019f,pin+out*.024f,.020f,.015f,machined,10);
    g.tube(pin+out*.024f,pin+out*.026f,.011f,bronze,8);
    g.tube(pin+out*.026f,pin+out*.027f,.006f,joint,6);
}

Mesh wraithCarrier(bool front) {
    const Spec& s=spec(Model::Wraith);
    Mesh mesh;
    Geo g{mesh};
    if(front) mudguard(g,s);
    for(float side : {-1.f,1.f}) {
        if(front) {
            const V3 anchor{-.103f,side*.108f,.145f};
            const V3 toe{-.167f,side*.097f,.064f};
            const V3 shoulder=forkShoulder(side);
            roller(g,anchor,side,true);
            roller(g,toe,side,true);
            g.cone(anchor,shoulder,.024f,.030f,wraithGraphite,12,false);
            g.beam(shoulder,{-.142f,side*.066f,.250f},.024f,.019f,wraithGraphite);
            const V3 heel{-.151f,side*.103f,.116f};
            g.beam(anchor,heel,.031f,.036f,carbon);
            g.beam(heel,toe,.030f,.032f,carbon);
            const Geo guard=g.local({-.103f,0,.145f},0,radians(110));
            constexpr WraithSection blade[]{
                {.009f,.106f,.126f,-.022f,.008f},
                {.034f,.100f,.140f,-.054f,.014f},
                {.076f,.101f,.144f,-.061f,.018f},
                {.120f,.102f,.138f,-.052f,.014f},
                {.170f,.109f,.124f,-.032f,-.010f},
                {.184f,.110f,.118f,-.022f,-.016f}
            };
            skin(guard,blade,sparProfile,lacquer(s.color),side);
            constexpr WraithSection trace[]{
                {.017f,.114f,.133f,-.016f,-.014f},
                {.036f,.127f,.142f,-.026f,-.020f},
                {.076f,.130f,.146f,-.027f,-.020f},
                {.120f,.124f,.140f,-.025f,-.019f},
                {.170f,.113f,.125f,-.022f,-.020f}
            };
            skin(guard,trace,chamfer,cyan,side);
        } else {
            for(float branch : {-1.f,1.f}) {
                const V3 pin=rearPin(side,branch);
                roller(g,pin,side,false);
                g.cone(pin,{.196f,side*.122f,0},.018f,.023f,wraithGraphite,10);
            }
        }
    }
    return mesh;
}
} // namespace

void wraith(Geo g,const Spec& s) {
    const Mat titanium{s.color,.29f,.74f,0,Surface::Paint};
    battery(g);
    charger(g);
    saddle(g);
    instrumentPod(g,titanium);
    for(float side : {-1.f,1.f}) {
        spar(g,side,titanium);
        scoop(g,side,titanium);
        frameLinks(g,side,titanium);
        coolantRail(g,side);
    }
    optics(g);
}

void wraithSuspension(Geo g,const Vehicle& v) {
    static const Mesh front=wraithCarrier(true),rear=wraithCarrier(false);
    const auto& s=spec(v.model);
    static const Mesh guards=[] {
        Mesh parts;
        const Mat paint{spec(Model::Wraith).color,.29f,.74f,0,Surface::Paint};
        for(float side : {-1.f,1.f}) handGuard({parts},side,paint);
        return parts;
    }();
    // Same raked steering head as the grips in NSCabin.
    const Frame stem=pose({.525f,0,.975f},0,.344f);
    const Frame bars=stem.compose(pose({},v.wheels[0].steer)).compose(pose({},0,-.344f))
                         .compose(pose(-stem.origin,0));
    g.mesh.append(guards,g.frame.compose(bars));
    Vehicle local{.model=v.model,.steerAngle=v.steerAngle,.wheels=v.wheels};
    local.wheels[0].spin=local.wheels[2].spin=0;
    const Frame fork=wheelFrame(local,0),arm=wheelFrame(local,2);
    g.mesh.append(front,g.frame.compose(fork));
    g.mesh.append(rear,g.frame.compose(arm));
    for(float side : {-1.f,1.f}) {
        const V3 crown{.587f,side*.096f,.802f};
        const V3 lower=fork.point(forkShoulder(side));
        // Keep the slider parallel to the steered wheel below the yoke.
        const V3 shaft=fork.vector(unit(V3{-.041f,0,.112f}));
        const V3 seal=lower+shaft*.082f;
        g.tube(lower,seal,.032f,wraithGraphite,12,false);
        g.tube(seal,seal+.009f*shaft,.034f,bronze,12);
        const V3 knuckle=lower+shaft*((.770f-lower.z)/shaft.z);
        g.tube(seal+.009f*shaft,knuckle,.021f,machined,12,false);
        g.tube(knuckle-.015f*shaft,knuckle+.014f*shaft,.026f,wraithGraphite,12);
        g.cone(knuckle,crown,.023f,.028f,carbon,10);

        const V3 pivot{-.365f,side*.143f,.372f};
        for(float branch : {-1.f,1.f}) {
            const V3 pin=arm.point(rearPin(side,branch));
            const V3 end=pivot+Up*(branch*.026f);
            g.cone(pin,end,.018f,.030f,wraithGraphite,8,false);
            const V3 rib{0,side,0};
            g.beam(lerp(pin,end,.08f)+rib*.018f,lerp(pin,end,.84f)+rib*.027f,
                   .005f,.011f,branch>0 ? steel(s.color) : bronze);
        }
    }
}

} // namespace night

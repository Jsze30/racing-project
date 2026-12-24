#include "NSMesh.h"

namespace night {
namespace {

constexpr Mat carbon{0x272c31,.39f,.22f};
constexpr Mat wraithGraphite=steel(0x43494c,.35f);
constexpr Mat machined=steel(0xd8d2c4,.22f);
constexpr Mat bronze=steel(0xb77b4e,.30f);
constexpr Mat joint{0x0e1319,.52f,.12f};
constexpr Mat cyan=lit(0x56edff,2.4f);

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

    // The light guide sits on a dark reveal spanning both panel joints.
    std::vector<WraithSection> reveal,guide;
    for(const WraithSection& p : panels) {
        const float z=lerp(p.bottom,p.top,.54f);
        const float h=.003f+.009f*smooth(-1.047f,-.85f,p.x)*smooth(.916f,.75f,p.x);
        reveal.push_back({p.x,p.outer-.007f,p.outer+.002f,z-h,z+h});
        const float r=.001f+.003f*smooth(-.614f,-.25f,p.x)*smooth(.9f,.7f,p.x);
        if(p.x>=-.614f && p.x<=.9f)
            guide.push_back({p.x,p.outer+.001f,p.outer+.0035f,z-r,z+r});
    }
    skin(g,reveal,chamfer,joint,side);
    skin(g,guide,chamfer,cyan,side);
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
    g.tube(head-.035f*axis,head+.154f*axis,.052f,wraithGraphite,24);
    g.tube(head+.125f*axis,head+.139f*axis,.056f,bronze,24);
    g.tube(head-.019f*axis,head+.010f*axis,.058f,machined,24);
}

void pivotBearing(Geo g,V3 center,float side,float radius) {
    const V3 axis{0,side,0};
    auto pin=[&](float a,float b,float r,Mat m,int facets=24) {
        g.tube(center+axis*a,center+axis*b,r*radius,m,facets);
    };
    pin(-.048f,0,1,wraithGraphite);
    pin(0,.005f,.83f,machined);
    pin(.005f,.007f,.68f,joint);
    pin(.007f,.010f,.53f,bronze);
    pin(.010f,.011f,.27f,joint,6);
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
    socket(g,.935f,{-.052f,.783f},{.052f,.783f},.040f,glass(0x8099ad));
    for(float side : {-1.f,1.f}) {
        socket(g,.935f,{side*.084f,.747f},{side*.106f,.827f},.019f,glass(0x237182));
        socket(g,-1.065f,{side*.101f,.740f},{side*.101f,.850f},.021f,lit(0xff2416,3));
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
    skin(g,sample(fairing),sparProfile,titanium,side);
}

} // namespace

void wraith(Geo g,const Spec& s) {
    const Mat titanium{s.color,.29f,.74f,0,Surface::Paint};
    battery(g);
    charger(g);
    saddle(g);
    for(float side : {-1.f,1.f}) {
        spar(g,side,titanium);
        frameLinks(g,side,titanium);
    }
    optics(g);
}

} // namespace night

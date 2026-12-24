#include "NSMesh.h"
#include <initializer_list>

namespace night {
namespace {

constexpr Mat Barrel = steel(0x282c34,.43f);
constexpr Mat WheelShadow = steel(0x15181e,.48f);
constexpr Mat Machined = steel(0xc5cbd0,.23f);
constexpr Mat WheelGunmetal = steel(0x535a64,.31f);
constexpr Mat Bronze = steel(0xb08051,.32f);
constexpr Mat Tread{0x23262a,.72f,0,0,Surface::Rubber};
constexpr Mat Sidewall{0x191c21,.72f,0,0,Surface::Rubber};
constexpr Mat Channel = rubber(0x0e1013);

// Both halves meet the same angular samples at the barrel centerline.
float treadSweep(bool bike) { return (bike ? 1.5f : 1.f)*Tau/64; }

V3 radial(float a) { return {std::cos(a),0,std::sin(a)}; }
V3 polar(float a,float r,float y) { return radial(a)*r + V3{0,y,0}; }

// Work on the +Y face. Turning the assembly over preserves winding and normals.
Geo wheelSide(Geo g,float side) {
    return g.local(Frame{{},{1,0,0},{0,side,0},{0,0,side}});
}

// Cross sections use (radius, axial distance), from the tread toward the axle.
// Keep the profile creases sharp while sharing normals around each circumference.
void band(Geo g,V2 a,V2 b,Mat mat,int steps=64,float start=0,float sweep=Tau) {
    const V2 n = unit(V2{b.y-a.y,a.x-b.x});
    std::uint32_t prevA=0,prevB=0;
    for (int i=0;i<=steps;++i) {
        const float u=float(i)/steps;
        const V3 out=radial((i==steps && sweep==Tau) ? start : start+sweep*u);
        const V3 normal=out*n.x+V3{0,n.y,0};
        const auto ia=g.vertex(out*a.x+V3{0,a.y,0},normal,{u,0},mat);
        const auto ib=g.vertex(out*b.x+V3{0,b.y,0},normal,{u,1},mat);
        if (i) {
            g.face(prevA,prevB,ib);
            g.face(prevA,ib,ia);
        }
        prevA=ia;
        prevB=ib;
    }
}

void annulus(Geo g,float inner,float outer,float y,float depth,Mat face,Mat edge,int steps=48) {
    band(g,{outer,y-depth},{outer,y},edge,steps);
    band(g,{outer,y},{inner,y},face,steps);
    band(g,{inner,y},{inner,y-depth},edge,steps);
    band(g,{inner,y-depth},{outer,y-depth},edge,steps);
}

// Each tread block spans two of the rim's 64 sectors. Insert a vertex on
// either side of every other sector boundary to cut a swept drainage groove.
void shoulder(Geo g,float radius,float width,float side,bool bike) {
    constexpr int samples=128;
    const int rows=bike ? 5 : 4;
    std::array<std::uint32_t,samples+1> last{},row{};
    for (int j=0;j<=rows;++j) {
        const float t=float(j)/rows;
        const bool end=j==0 || j==rows;
        const float slope=bike ? radians(75)*t : radians(65)*t*t;
        const float r=bike ? radius-width*(1-std::cos(slope))
                           : radius-.003f-.023f*t*t*t*t;
        const float y=bike ? width*std::sin(slope)
                           : width*lerp(.54f,.97f,1.5f*t-.5f*t*t);
        const float sweep=side*treadSweep(bike)*t*(1.4f-.4f*t);
        for (int i=0;i<=samples;i+=end ? 2 : 1) {
            const int k=i%4;
            const float center=Tau*(i%samples)/samples+sweep;
            const float angle=center+(k==1 ? -.036f : k==3 ? .036f : 0);
            const V3 out=radial(angle);
            const V3 normal=out*std::cos(slope)+V3{0,std::sin(slope),0};
            const bool groove=k==0 && !end;
            const V3 p=out*r+V3{0,y,0}-normal*(groove ? .0045f : 0.f);
            row[i]=g.vertex(p,normal,{float(i)/4,t},groove ? Channel : Tread);
        }
        if (j) {
            for (int i=0;i<samples;i+=2) {
                if (j==1) {
                    g.face(last[i],row[i],row[i+1]);
                    g.face(last[i],row[i+1],last[i+2]);
                    g.face(last[i+2],row[i+1],row[i+2]);
                } else if (j==rows) {
                    g.face(last[i],row[i],last[i+1]);
                    g.face(last[i+1],row[i],row[i+2]);
                    g.face(last[i+1],row[i+2],last[i+2]);
                } else {
                    for (int k=i;k<i+2;++k) {
                        g.face(last[k],row[k],row[k+1]);
                        g.face(last[k],row[k+1],last[k+1]);
                    }
                }
            }
        }
        last=row;
    }
}

void tire(Geo g,float radius,float width,float rim,float side,bool bike) {
    if (!bike) {
        const V2 center{radius-.006f,0},slot{radius-.006f,.004f};
        const V2 crown{radius,.007f},edge{radius-.001f,width*.45f};
        const V2 in{radius-.007f,width*.47f},out{radius-.007f,width*.52f};
        band(g,center,slot,Channel);
        band(g,slot,crown,Sidewall);
        band(g,crown,edge,Tread);
        band(g,edge,in,Sidewall);
        band(g,in,out,Channel);
        band(g,out,{radius-.003f,width*.54f},Sidewall);
    }
    shoulder(g,radius,width,side,bike);
    const float angle=side*treadSweep(bike);
    const V2 shoulderEnd=bike ? V2{radius-width*(1-std::cos(radians(75))),width*std::sin(radians(75))}
                              : V2{radius-.026f,width*.97f};
    const V2 wall{lerp(shoulderEnd.x,rim,.32f),width};
    const V2 ridge{lerp(shoulderEnd.x,rim,.48f),width-.001f};
    const V2 bead{rim,width*.91f};
    band(g,shoulderEnd,wall,Sidewall,64,angle);
    band(g,wall,ridge,Sidewall,64,angle);
    band(g,ridge,{ridge.x-.002f,width},rubber(0x323439),64,angle);
    band(g,{ridge.x-.002f,width},bead,Sidewall,64,angle);
}

void rimLip(Geo g,float rim,float w,float side,bool bike,Mat finish) {
    const float angle=side*treadSweep(bike);
    const V2 bead{rim,w*.91f},lip{rim-.003f,w*.94f},flat{rim-.010f,w*.94f};
    const V2 inset{rim-.015f,w*.89f},bed{rim-.019f,w*.76f};
    band(g,bead,lip,Machined,64,angle);
    band(g,lip,flat,finish,64,angle);
    band(g,flat,inset,Barrel,64,angle);
    band(g,inset,bed,finish,64,angle);
    band(g,bed,{bed.x,0},Barrel,64,angle);
}

void valve(Geo g,float rim,float w,float a) {
    const V3 root=polar(a,rim-.012f,.89f*w);
    const V3 tip=polar(a,rim-.029f,.91f*w);
    g.tube(root,tip,.004f,WheelShadow,8);
    g.tube(lerp(root,tip,.68f),tip-radial(a)*.002f,.0048f,Machined,8);
}

// Each sector is pierced all the way through. The two adjacent sectors
// alternate drill radii so their cooling passages cover separate wear tracks.
void rotor(Geo g,float inner,float outer,float y,float thickness,int sectors) {
    const Mat iron=steel(0x989791,.44f);
    const V3 depth{0,thickness,0};
    const float step=Tau/sectors;
    const float mid=(inner+outer)*.5f;
    for (int i=0;i<sectors;++i) {
        const float a=i*step,b=a+.5f*step,c=((i+1)%sectors)*step;
        const V3 boundary[]={
            polar(a,inner,y),polar(b,inner,y),polar(c,inner,y),polar(c,mid,y),
            polar(c,outer,y),polar(b,outer,y),polar(a,outer,y),polar(a,mid,y)
        };
        const V3 center=polar(b,lerp(inner,outer,i%2 ? .69f : .31f),y);
        const auto drill=[&](int k) {
            const float angle=(k-3)*Pi*.25f;
            return center+(radial(b+Pi*.5f)*std::cos(angle)+radial(b)*std::sin(angle))*.004f;
        };
        for (int k=0;k<8;++k) {
            const V3 p=boundary[k],q=boundary[(k+1)%8],u=drill(k),v=drill((k+1)%8);
            g.quad(p,q,v,u,iron);
            g.quad(q-depth,p-depth,u-depth,v-depth,iron);
            g.quad(u,v,v-depth,u-depth,WheelShadow);
        }
    }
    band(g,{outer,y-thickness},{outer,y},Machined,2*sectors);
    band(g,{inner,y},{inner,y-thickness},Barrel,2*sectors);
}

void boltCircle(Geo g,float r,float y,int count,float size,Mat finish,float phase=0) {
    for (int i=0;i<count;++i) {
        const V3 p=polar(phase+Tau*i/count,r,y);
        const V3 rise{0,size,0};
        g.tube(p-rise*.2f,p+rise*.24f,size*1.32f,WheelShadow,10);
        g.tube(p+rise*.2f,p+rise*.76f,size,finish,6);
    }
}

// Stations specify radius, sweep and half-span in radians, and face height.
// The crown and cut edges follow the twist of the web from the hub to the rim.
template<int slices=2>
void blade(Geo g,float base,float hand,std::initializer_list<std::array<float,4>> stations,
           float depth,Mat face,Mat bevel,Mat flank,bool closeTip=false) {
    std::array<V3,4+2*slices> prev{},section{};
    bool first=true;
    for (const auto& [r,sweep,span,y] : stations) {
        const float a=base+hand*sweep;
        const float cut=std::min(.004f/r,.32f*span);
        int n=0;
        section[n++]=polar(a-span,r,y-depth);
        section[n++]=polar(a-span,r,y-.004f);
        for (int j=0;j<=slices;++j) {
            const float t=2.f*j/slices-1;
            section[n++]=polar(a+(span-cut)*t,r,y+.0015f*(1-t*t));
        }
        section[n++]=polar(a+span,r,y-.004f);
        for (int j=slices;j>0;--j)
            section[n++]=polar(a+span*(2.f*j/slices-1),r,y-depth);
        if (!first) {
            for (int j=0;j<n;++j) {
                const int k=(j+1)%n;
                const Mat m=(j==1 || j==slices+2) ? bevel : (j>=2 && j<slices+2 ? face : flank);
                g.quad(prev[j],prev[k],section[k],section[j],m);
            }
        }
        prev=section;
        first=false;
    }
    if (closeTip) {
        V3 center{};
        for (V3 p : prev) center+=p;
        center=center/float(prev.size());
        for (std::size_t i=0;i<prev.size();++i)
            g.tri(center,prev[i],prev[(i+1)%prev.size()],flank);
    }
}

void carHub(Geo g,Model model,float y,Mat finish) {
    const bool centerLock=model==Model::Vesper;
    g.tube({0,-.012f,0},{0,y-.005f,0},.074f,Barrel,40);
    g.cone({0,y-.006f,0},{0,y,0},.074f,.068f,finish,40);
    g.tube({0,y-.001f,0},{0,y+.004f,0},.035f,WheelShadow,32);
    if (centerLock) {
        g.tube({0,y+.003f,0},{0,y+.015f,0},.030f,Machined,12);
        g.tube({0,y+.014f,0},{0,y+.017f,0},.021f,WheelShadow,12);
    } else {
        boltCircle(g,.051f,y,5,.009f,Machined,Pi/5);
        g.cone({0,y+.003f,0},{0,y+.008f,0},.029f,.024f,WheelGunmetal,24);
        const Mat cap=model==Model::Kestrel ? lacquer(0xc73523) : finish;
        band(g,{.022f,y+.009f},{.017f,y+.009f},cap,24);
    }
}

void carFace(Geo g,Model model,float radius,float rim,float width,float hand,bool front,Mat finish) {
    const float edge=rim-.014f;
    const float y=width*.88f;
    const float hub=std::max(.099f,y-(model==Model::Alba ? .009f : front ? .024f : .036f));
    constexpr float disc=.042f;
    const float outer=radius*.56f;
    const float inner=outer-.060f;
    rotor(g,inner,outer,disc,.024f,36);
    annulus(g,.067f,inner+.001f,disc-.002f,.018f,WheelGunmetal,Barrel);
    boltCircle(g,inner-.013f,disc-.002f,10,.005f,Bronze);
    carHub(g,model,hub,finish);

    switch (model) {
    case Model::Kestrel:
        for (int i=0;i<5;++i) {
            const float a=i*Tau/5;
            blade(g,a,hand,{{.061f,0,.39f,hub-.004f},{.106f,.022f,.212f,hub+.006f}},
                  .024f,finish,Machined,Barrel,true);
            for (float branch : {-1.f,1.f}) {
                blade(g,a,hand,{
                    {.104f,.022f+branch*.106f,.106f,hub+.005f},
                    {.155f,.045f+branch*.164f,.071f,y-.007f},
                    {edge,.075f+branch*.235f,.073f,y-.002f}},
                    .025f,finish,Machined,Barrel);
            }
        }
        break;
    case Model::Alba:
        annulus(g,edge-.033f,edge,y+.001f,.016f,finish,WheelGunmetal,64);
        annulus(g,.065f,.111f,y,.018f,finish,WheelGunmetal,64);
        for (int i=0;i<6;++i) {
            blade<6>(g,i*Tau/6,hand,{
                {.106f,0,.50f,y-.003f},{.139f,.096f,.425f,y-.002f},
                {.206f,.285f,.34f,y-.002f},{edge-.023f,.38f,.406f,y-.003f}},
                .013f,finish,Machined,Barrel);
        }
        break;
    case Model::Vesper:
        for (int i=0;i<10;++i) {
            blade(g,i*Tau/10,hand,{
                {.062f,0,.227f,hub-.004f},{.116f,.065f,.102f,hub+.008f},
                {.199f,.177f,.049f,y-.005f},{edge,.202f,.061f,y-.002f}},
                .024f,Bronze,steel(0xe2bb80,.25f),steel(0x674532,.41f));
        }
        break;
    case Model::Halcyon:
        for (int i=0;i<4;++i) {
            const float a=i*Tau/4;
            blade<5>(g,a,hand,{
                {.060f,0,.638f,hub-.005f},{.138f,.089f,.483f,y-.008f},
                {.211f,.257f,.36f,y},{edge,.412f,.389f,y-.004f}},
                .023f,finish,steel(0xb88a64),Barrel);
            band(g,{edge-.025f,y+.002f},{edge-.030f,y+.002f},
                 lit(0xc1bbff,1.35f),6,a+hand*.34f-.17f,.34f);
        }
        break;
    default: break;
    }
}

void kiteDisc(Geo g,bool front) {
    const float y=front ? .055f : .069f;
    const float outer=front ? .155f : .115f;
    const float inner=outer-.043f;
    rotor(g,inner,outer,y,.006f,front ? 28 : 20);
    annulus(g,inner-.013f,inner+.001f,y-.0005f,.005f,WheelGunmetal,Barrel,40);
    for (int i=0;i<6;++i) {
        blade(g,i*Tau/6,1,{{.035f,-.20f,.24f,y-.001f},{inner-.010f,0,.116f,y-.001f}},
              .006f,WheelGunmetal,Machined,Barrel);
    }
    boltCircle(g,inner-.006f,y-.0005f,6,.0045f,Bronze);
}

void kiteWheel(Geo g,float rim,bool front) {
    const float half=front ? .062f : .079f;
    g.tube({0,-half,0},{0,half,0},.041f,Barrel,32);
    for (float side : {-1.f,1.f}) {
        Geo face=wheelSide(g,side);
        if (front || side>0) kiteDisc(face,front);
        face.cone({0,half-.001f,0},{0,half+.004f,0},.037f,.028f,WheelGunmetal,24);
        face.tube({0,half+.003f,0},{0,half+.010f,0},.019f,Machined,12);
        face.tube({0,half+.009f,0},{0,half+.011f,0},.012f,WheelShadow,12);
        band(face,{rim-.004f,front ? .057f : .085f},{rim-.008f,front ? .057f : .085f},
             lacquer(0xd4322b));
    }
    // One shared casting spans the hub between the two brake planes.
    for (int i=0;i<3;++i) {
        for (float hand : {-1.f,1.f})
            blade(g,Tau*i/3,hand,{
                {.036f,.254f,.250f,.019f},{.093f,.208f,.113f,.017f},
                {.152f,.258f,.060f,.017f},{rim-.015f,.377f,.075f,.019f}},
                .036f,steel(0x67554b),Bronze,Barrel);
    }
}

void wraithWheel(Geo g,float rim,float radius,bool front,Mat finish) {
    const float outer=.62f*radius;
    const float inner=outer-.043f;
    const float face=front ? .030f : .041f;
    const float bed=rim-.016f;
    for (float side : {-1.f,1.f}) {
        const Geo f=wheelSide(g,side);
        band(f,{bed,face},{bed-.012f,face+.003f},finish);
        band(f,{bed-.012f,face+.003f},{bed-.019f,face},Machined);
        band(f,{bed-.019f,face},{inner+.012f,face},Barrel);
        band(f,{inner+.012f,face},{inner+.005f,face-.004f},finish);
        band(f,{inner+.005f,face-.004f},{inner-.005f,face-.004f},WheelGunmetal);
        band(f,{inner-.005f,face-.004f},{inner-.005f,0},WheelShadow);
        for (int i=0;i<12;++i) {
            const float a=i*Tau/12;
            band(f,{bed-.022f,face+.001f},{bed-.026f,face+.001f},
                 lit(0x50d5dd,1.45f),5,a,.395f);
            band(f,{bed-.030f,face+.001f},{bed-.036f,face+.001f},finish,4,a,.31f);
        }
        if ((side<0)==front) {
            const float y=front ? .059f : .070f;
            rotor(f,inner,outer,y,.006f,32);
            annulus(f,inner-.007f,inner+.001f,y-.001f,y-face+.004f,WheelGunmetal,WheelShadow,64);
            boltCircle(f,inner-.003f,y-.001f,12,.003f,Bronze);
        } else {
            boltCircle(f,inner+.019f,face,12,.004f,Machined);
        }
    }
}

} // namespace

void wheel(Geo g,const Spec& s,bool front,bool left) {
    const float radius=front ? s.frontRadius : s.rearRadius;
    float width=front ? .060f : .090f;
    float rim=.216f;
    Mat finish=WheelGunmetal;
    switch (s.model) {
    case Model::Kestrel:
        width=front ? .1225f : .1525f;
        rim=front ? .251f : .265f;
        finish=steel(0x89919b,.27f);
        break;
    case Model::Alba:
        width=.1275f;
        rim=.273f;
        finish=steel(0xc5c4be,.30f);
        break;
    case Model::Vesper:
        width=front ? .1325f : .1575f;
        rim=front ? .264f : .278f;
        finish=Bronze;
        break;
    case Model::Halcyon:
        width=front ? .1375f : .1475f;
        rim=.279f;
        finish=steel(0x544d65,.24f);
        break;
    case Model::Kite: break;
    case Model::Wraith:
        rim=front ? .238f : .247f;
        finish=steel(0xb6a389,.29f);
        break;
    }
    const float hand=left ? -1.f : 1.f;
    for (float side : {-1.f,1.f}) {
        Geo face=wheelSide(g,side);
        tire(face,radius,width,rim,side,s.bike);
        rimLip(face,rim,width,side,s.bike,finish);
    }
    const Geo face=wheelSide(g,s.bike ? 1.f : hand);
    valve(face,rim,width,.51f);
    if (s.model==Model::Kite) kiteWheel(g,rim,front);
    else if (s.model==Model::Wraith) wraithWheel(g,rim,radius,front,finish);
    else carFace(face,s.model,radius,rim,width,hand,front,finish);
}

} // namespace night

#include "NSMesh.h"
#include <initializer_list>

namespace night {
namespace {

constexpr Mat Barrel = steel(0x282c34,.43f);
constexpr Mat WheelShadow = steel(0x15181e,.48f);
constexpr Mat Machined = steel(0xc5cbd0,.23f);
constexpr Mat WheelGunmetal = steel(0x535a64,.31f);
constexpr Mat Bronze = steel(0xb08051,.32f);
constexpr Mat Iron = steel(0x989791,.44f);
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

void tire(Geo g,float radius,float width,float rim,float side,const Spec& s) {
    const bool bike=s.bike;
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
    const bool ribbed=s.model==Model::P1 || s.model==Model::MissionS || s.model==Model::SVJ;
    const V2 wall{lerp(shoulderEnd.x,rim,.32f),ribbed ? width-.0006f : width};
    const V2 bead{rim,width*.91f};
    band(g,shoulderEnd,wall,Sidewall,64,angle);
    if (ribbed) {
        // Molded shoulder rib and rim protector. Scale the reveal to the
        // available sidewall so it still reads on the shorter SVJ rears.
        const float height=shoulderEnd.x-rim;
        const float rib=s.model==Model::MissionS ? .012f : s.model==Model::SVJ ? .020f : .016f;
        const V2 belt{rim+height*.40f,wall.y-.0006f};
        const V2 seam{belt.x-.002f,width-.002f};
        const V2 guard{rim+height*.17f,width-.003f};
        band(g,wall,belt,rubber(0x202328),64,angle);
        band(g,belt,seam,Channel,64,angle);
        band(g,seam,guard,Sidewall,64,angle);
        band(g,guard,{rim+.004f,width-.003f},rubber(0x26292d),64,angle);
        band(g,{rim+.004f,width-.003f},bead,Channel,64,angle);
        // Low relief ribs sit in short groups between smooth sidewall panels.
        for (int i=0;i<4;++i) {
            for (int j=0;j<5;++j) {
                const float a=i*Pi*.5f+j*rib*1.8f;
                band(g,{wall.x-.001f,width},{belt.x+.001f,wall.y},rubber(0x292c30),1,a,rib);
            }
        }
        return;
    }
    const V2 ridge{lerp(shoulderEnd.x,rim,.48f),width-.001f};
    band(g,wall,ridge,Sidewall,64,angle);
    band(g,ridge,{ridge.x-.002f,width},rubber(0x323439),64,angle);
    band(g,{ridge.x-.002f,width},bead,Sidewall,64,angle);
}

// A narrow belt still carries the load. The shoulder is gone, leaving the
// barrel exposed between the torn belt edge and the rubber on the bead.
void shreddedTire(Geo g,float radius,float w,float rim,float side,bool bike,int phase) {
    const float height=radius-rim;
    const float start=side*treadSweep(bike);
    const Mat ply=rubber(0x454343);
    const Mat cord{0x998d77,.76f};
    const Mat surfaces[]={Tread,Sidewall,ply,Channel,Barrel,Channel,ply,Sidewall};
    std::array<V3,9> prev{};
    for (int i=0;i<=64;++i) {
        const int k=i%64;
        const float a=start+Tau*(float(k)/64);
        const V3 out=radial(a);
        const auto at=[&](float r,float y) { return out*r+V3{0,y*w,0}; };
        Rng rng{static_cast<unsigned>(k+phase*64)};
        const float edge=rng.range(.31f,.61f);
        const float belt=radius-height*rng.range(.08f,.26f);
        // Leave a few long, folded flaps among short stubs. Keep both edges
        // of each flap connected to the neighboring cross sections.
        const float wave=std::sin(5*a+phase)+.55f*std::cos(9*a-phase);
        const float flap=sat(.48f*wave+rng.range(-.18f,.46f));
        const float torn=rim+lerp(.004f,height-.002f,flap);
        const float fold=.08f*flap;
        const std::array<V3,9> row{
            at(radius,0),at(radius-.001f,.22f),at(belt,edge),
            at(belt-.005f,edge-.03f),at(rim+.002f,edge-.05f),
            at(rim+.002f,.76f),at(torn,.79f+fold),at(torn,.91f+fold),at(rim,.91f)
        };
        if (i) {
            for (std::size_t j=0;j<std::size(surfaces);++j)
                g.quad(prev[j],prev[j+1],row[j+1],row[j],surfaces[j]);
        }
        if (flap>.58f && k%2==0) {
            for (float offset : {.82f,.88f}) {
                const V3 root=at(torn-.002f,offset+fold);
                const float sweep=side*rng.range(.055f,.135f);
                const V3 bend=polar(a+sweep*.4f,torn+.0005f,(offset+fold)*w);
                const V3 end=polar(a+sweep,radius-.002f,(offset+.095f)*w);
                g.tube(root,bend,.0012f,cord,5);
                g.tube(bend,end,.0012f,cord,5);
            }
        }
        prev=row;
    }
}

void rimLip(Geo g,float rim,float w,float side,const Spec& s,Mat finish,bool failed) {
    const float angle=side*treadSweep(s.bike);
    const V2 bead{rim,w*.91f},lip{rim-.003f,w*.94f},flat{rim-.010f,w*.94f};
    const V2 inset{rim-.015f,w*.89f},bed{rim-.019f,w*.76f};
    band(g,bead,lip,s.model==Model::P1 ? WheelGunmetal : Machined,64,angle);
    if (failed) {
        // Cut the abrasion into the face itself so it cannot flicker over the finish.
        V3 lastLip{},lastCut{},lastFlat{};
        for (int i=0;i<=64;++i) {
            const float a=angle+Tau*(float(i%64)/64);
            const float wear=sat(.55f+.48f*std::sin(4*a)+.32f*std::cos(13*a));
            const V3 outer=polar(a,lip.x,lip.y),inner=polar(a,flat.x,flat.y);
            const V3 cut=lerp(outer,inner,.09f+.81f*wear);
            if (i) {
                g.quad(lastLip,lastCut,cut,outer,wear>.65f ? steel(0xb2afa9,.57f) : WheelGunmetal);
                g.quad(lastCut,lastFlat,inner,cut,finish);
            }
            lastLip=outer;
            lastCut=cut;
            lastFlat=inner;
        }
    } else band(g,lip,flat,finish,64,angle);
    band(g,flat,inset,Barrel,64,angle);
    band(g,inset,bed,s.model==Model::MissionS ? WheelShadow : finish,64,angle);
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
void rotor(Geo g,float inner,float outer,float y,float thickness,int sectors,Mat track=Iron) {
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
            g.quad(p,q,v,u,track);
            g.quad(q-depth,p-depth,u-depth,v-depth,track);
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
           float depth,Mat face,Mat bevel,Mat flank,bool closeTip=false,float flute=0) {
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
            const float crown=.0015f*(1-t*t)-flute*sat(1-2*std::abs(t));
            section[n++]=polar(a+(span-cut)*t,r,y+crown);
        }
        section[n++]=polar(a+span,r,y-.004f);
        for (int j=slices;j>0;--j)
            section[n++]=polar(a+span*(2.f*j/slices-1),r,y-depth);
        if (!first) {
            for (int j=0;j<n;++j) {
                const int k=(j+1)%n;
                const bool groove=flute>0 && (j==slices/2+1 || j==slices/2+2);
                const Mat m=(j==1 || j==slices+2) ? bevel : (j>=2 && j<slices+2 && !groove ? face : flank);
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
    g.tube({0,-.012f,0},{0,y-.005f,0},.074f,Barrel,40);
    const bool dial=model==Model::MissionS;
    g.cone({0,y-.006f,0},{0,y,0},.074f,.068f,dial ? WheelShadow : finish,40);
    if (model==Model::SVJ || model==Model::Vesper || dial) {
        const bool svj=model==Model::SVJ;
        const Mat lock=svj ? steel(0x34363a,.26f) : dial ? WheelGunmetal : Machined;
        const int teeth=svj ? 18 : 12;
        g.cone({0,y-.001f,0},{0,y+.004f,0},.053f,.048f,WheelShadow,40);
        g.cone({0,y+.003f,0},{0,y+.014f,0},.041f,.034f,lock,2*teeth);
        for (int i=0;i<teeth;++i) {
            blade<1>(g,Tau*i/teeth,1,{
                {.026f,0,.139f,y+.015f},{.043f,0,.081f,y+.012f}},
                .009f,lock,lock,Barrel,true);
        }
        g.cone({0,y+.013f,0},{0,y+.017f,0},.030f,.026f,WheelShadow,32);
        band(g,{.027f,y+.016f},{.024f,y+.0175f},dial ? Machined : finish,32);
        return;
    }
    const bool p1=model==Model::P1;
    boltCircle(g,.051f,y,5,p1 ? .010f : .009f,p1 ? Barrel : Machined,Pi/5);
    if (p1) {
        g.cone({0,y-.001f,0},{0,y+.006f,0},.037f,.022f,finish,32);
        g.tube({0,y+.005f,0},{0,y+.008f,0},.021f,WheelShadow,32);
        band(g,{.022f,y+.006f},{.020f,y+.008f},Machined,32);
    } else {
        g.tube({0,y-.001f,0},{0,y+.004f,0},.035f,WheelShadow,32);
        g.cone({0,y+.003f,0},{0,y+.008f,0},.029f,.024f,WheelGunmetal,24);
        const Mat cap=model==Model::Kestrel ? lacquer(0xc73523) : finish;
        band(g,{.022f,y+.009f},{.017f,y+.009f},cap,24);
    }
}

// Loft five individual shells between a rounded opening and the sector
// perimeter. The black return down each side leaves a narrow radial seam.
void dialFace(Geo g,float rim,float y,Mat finish) {
    constexpr int steps=32;
    for (int i=0;i<5;++i) {
        const float base=i*Tau/5;
        blade(g,base+Pi/5,1,{
            {.22f*rim,0,.112f,y-.027f},{.57f*rim,0,.052f,y-.012f},
            {.98f*rim,0,.031f,y-.006f}},
            .012f,WheelShadow,Barrel,WheelShadow);
        std::array<V3,6> prev{};
        std::uint32_t lastEdge=0,lastOpening=0;
        for (int j=0;j<=steps;++j) {
            const V2 d=dir((j%steps)*Tau/steps);
            const V2 square=d/std::max(std::abs(d.x),std::abs(d.y));
            const auto point=[&](float r,float a) {
                const float dish=.031f*(1-r)*(1-r);
                return polar(base+a,r*rim,y-dish);
            };
            const float r=.61f+.376f*square.x;
            const V3 edge=point(r,(Pi/5-.017f/r)*square.y);
            const V3 opening=point(.658f+.265f*d.x,.424f*d.y*(1-.095f*d.x));
            const V3 cut=unit(opening-edge)*.003f;
            const V3 drop{0,.004f,0},depth{0,.025f,0};
            const std::array<V3,6> row{
                edge-depth,edge-drop,edge+cut,opening-cut,opening-drop,opening-depth
            };
            // Smooth the dished face across sectors, retaining the lip crease.
            const auto faceVertex=[&](V3 p) {
                const V3 out{p.x,0,p.z};
                const float slope=.062f*(1-len(out)/rim)/rim;
                return g.vertex(p,V3{0,1,0}-unit(out)*slope,{p.x,p.z},finish);
            };
            const auto a=faceVertex(row[2]),b=faceVertex(row[3]);
            if (j) {
                g.face(lastEdge,lastOpening,b);
                g.face(lastEdge,b,a);
                for (int k : {0,1,3,4,5}) {
                    const int next=(k+1)%6;
                    const Mat m=k==1 || k==3 ? Machined : WheelShadow;
                    g.quad(prev[k],prev[next],row[next],row[k],m);
                }
            }
            lastEdge=a;
            lastOpening=b;
            prev=row;
        }
    }
}

void carFace(Geo g,Model model,float radius,float rim,float width,float hand,bool front,Mat finish) {
    const float edge=rim-.014f;
    const float y=width*.88f;
    // The fixed caliper and bosses stop 66 mm from the wheel center plane.
    // Keep the shallowest front web above them, and dish the wide rears.
    const float hub=model==Model::MissionS ? width*.94f-.019f :
                    std::max(.099f,y-(model==Model::Alba ? .009f : front ? .024f : .036f));
    constexpr float disc=.042f;
    const float outer=radius*.56f;
    const float inner=outer-.060f;
    const bool ceramic=model==Model::P1 || model==Model::MissionS || model==Model::SVJ;
    rotor(g,inner,outer,disc,.024f,36,ceramic ? steel(0x625e59,.55f) : Iron);
    if (ceramic) {
        band(g,{outer,disc},{outer-.003f,disc+.0008f},WheelGunmetal,72);
        band(g,{inner+.004f,disc+.0008f},{inner,disc},Barrel,72);
    }
    annulus(g,.067f,inner+.001f,disc-.002f,.018f,WheelGunmetal,Barrel);
    boltCircle(g,inner-.013f,disc-.002f,10,.005f,Bronze);
    carHub(g,model,hub,finish);

    switch (model) {
    case Model::P1:
        // Ten slim, nearly radial spokes. The root blends into the lug
        // circle and the narrow tips climb over the stepped inner lip.
        for (int i=0;i<10;++i) {
            blade(g,(i+.5f)*Tau/10,1,{
                {.064f,0,.299f,hub-.003f},{.078f,0,.190f,hub+.001f},
                {.099f,0,.098f,hub+.004f},{.155f,0,.048f,y-.003f},
                {edge-.015f,0,.027f,y},{rim-.005f,0,.031f,width*.94f+.001f}},
                .022f,finish,steel(0x8a9298,.22f),Barrel,true);
        }
        band(g,{edge,y+.001f},{edge-.004f,y-.002f},WheelGunmetal);
        band(g,{edge-.004f,y-.002f},{edge-.006f,y-.013f},Barrel);
        break;
    case Model::MissionS:
        dialFace(g,rim,width*.94f+.002f,finish);
        break;
    case Model::SVJ:
        for (int i=0;i<7;++i) {
            const float a=i*Tau/7;
            const Mat highlight=steel(0xd6bb99,.25f),shadow=steel(0x604b39,.38f);
            const float fork=.64f*rim;
            const float crown=lerp(hub,y,.68f);
            blade<4>(g,a,1,{
                {.053f,0,.336f,hub-.002f},{.080f,0,.191f,hub+.003f},
                {fork-.013f,0,.079f,crown-.002f},{fork,0,.082f,crown}},
                .024f,finish,highlight,shadow,true,.005f);
            for (float branch : {-1.f,1.f}) {
                blade(g,a,branch,{
                    {fork-.004f,.037f,.042f,crown-.001f},
                    {fork+.010f,.111f,.041f,crown+.002f},
                    {edge-.005f,.284f,.025f,y},{rim-.006f,.316f,.032f,width*.94f}},
                    .021f,finish,highlight,shadow,true);
            }
            // Alternating trapezoidal windows and short reliefs in the lip.
            band(g,{rim-.003f,width*.94f+.001f},{rim-.009f,width*.94f+.001f},Barrel,4,a+Pi/7-.117f,.234f);
            blade<8>(g,a,1,{
                {edge-.011f,0,.232f,y-.003f},{rim-.007f,0,.297f,width*.94f-.002f}},
                .016f,finish,highlight,shadow);
        }
        break;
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
        annulus(g,edge-.021f,edge,y+.001f,.016f,WheelGunmetal,Barrel,64);
        annulus(g,.065f,.102f,y,.018f,finish,WheelGunmetal,64);
        band(g,{.100f,y+.0005f},{.094f,y+.002f},Machined);
        for (int i=0;i<6;++i) {
            const float a=i*Tau/6;
            blade<6>(g,a,hand,{
                {.096f,0,.48f,y-.003f},{.126f,.085f,.350f,y+.001f},
                {.184f,.273f,.245f,y+.003f},{edge-.035f,.388f,.261f,y+.004f},
                {edge-.014f,.416f,.296f,y-.002f}},
                .016f,finish,Machined,Barrel);
            blade(g,a,hand,{
                {.112f,-.365f,.113f,y-.009f},{.179f,-.109f,.080f,y-.007f},
                {edge-.016f,-.016f,.103f,y-.004f}},
                .011f,WheelGunmetal,Machined,Barrel);
            band(g,{edge-.003f,y+.002f},{edge-.015f,y+.003f},finish,9,a+hand*.42f-.331f,.662f);
        }
        break;
    case Model::Vesper:
        for (int i=0;i<5;++i) {
            const float a=i*Tau/5;
            const Mat gold=steel(0xe2bb80,.25f),shadow=steel(0x674532,.41f);
            blade<4>(g,a,hand,{
                {.055f,0,.427f,hub-.003f},{.099f,.075f,.211f,hub+.005f},
                {.161f,.246f,.101f,y-.006f},{edge-.026f,.377f,.058f,y},
                {edge,.385f,.075f,y-.002f}},
                .023f,finish,gold,shadow,false,.004f);
            blade(g,a,hand,{
                {.084f,-.106f,.101f,hub},{.134f,-.134f,.071f,hub+.006f},
                {.193f,-.211f,.042f,y-.006f},{edge,-.288f,.058f,y-.003f}},
                .021f,finish,gold,shadow);
        }
        break;
    case Model::Halcyon:
        for (int i=0;i<4;++i) {
            const float a=i*Tau/4;
            const Mat copper=steel(0xd09c76,.27f);
            blade<6>(g,a,hand,{
                {.060f,0,.628f,hub-.004f},{.138f,.117f,.391f,y-.007f},
                {.202f,.324f,.254f,y},{edge-.028f,.423f,.277f,y+.003f},
                {edge,.452f,.320f,y-.002f}},
                .023f,finish,copper,Barrel);
            blade(g,a,hand,{
                {.087f,-.376f,.168f,hub-.004f},{.154f,-.354f,.083f,y-.013f},
                {edge,-.134f,.095f,y-.006f}},
                .019f,WheelGunmetal,copper,Barrel);
            band(g,{edge-.023f,y+.005f},{edge-.037f,y+.005f},WheelShadow,7,a+hand*.42f-.208f,.416f);
            band(g,{edge-.027f,y+.006f},{edge-.032f,y+.006f},
                 lit(0xc1bbff,1.35f),6,a+hand*.42f-.17f,.34f);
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

float failedRadius(const Spec& s,bool front) {
    const float radius=front ? s.frontRadius : s.rearRadius;
    return radius-std::min(radius*(s.bike ? .14f : .17f),s.bike ? .045f : .074f);
}

void wheel(Geo g,const Spec& s,bool front,bool left,bool failed) {
    const float radius=front ? s.frontRadius : s.rearRadius;
    float width=front ? .060f : .090f;
    float rim=.216f;
    Mat finish=WheelGunmetal;
    // Nominal diameter is measured at the bead seat, below the outer flange.
    const auto flange=[](float inches) { return inches*.0127f+.010f; };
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
    case Model::P1:
        width=front ? .1225f : .1575f;
        rim=flange(front ? 19 : 20);
        finish=steel(0x45505b,.23f);
        break;
    case Model::MissionS:
        width=front ? .1375f : .1625f;
        rim=flange(front ? 20 : 21);
        finish=steel(0xe4e5e3,.26f);
        break;
    case Model::SVJ:
        width=front ? .1275f : .1775f;
        rim=flange(front ? 20 : 21);
        finish=steel(0xab8966,.31f);
        break;
    }
    const float hand=left ? -1.f : 1.f;
    for (float side : {-1.f,1.f}) {
        Geo face=wheelSide(g,side);
        if (failed) {
            const int phase=(front ? 4 : 0)+(left ? 2 : 0)+(side>0 ? 1 : 0);
            shreddedTire(face,failedRadius(s,front),width,rim,side,s.bike,phase);
        } else tire(face,radius,width,rim,side,s);
        rimLip(face,rim,width,side,s,finish,failed);
    }
    const Geo face=wheelSide(g,s.bike ? 1.f : hand);
    valve(face,rim,width,s.model==Model::P1 ? 0.f : s.model==Model::MissionS ? Pi/5 : .51f);
    if (s.model==Model::Kite) kiteWheel(g,rim,front);
    else if (s.model==Model::Wraith) wraithWheel(g,rim,radius,front,finish);
    else carFace(face,s.model,radius,rim,width,hand,front,finish);
}

} // namespace night

#include "NSMesh.h"
#include <initializer_list>

namespace night {
namespace {

constexpr Mat Barrel = steel(0x282c34,.43f);
constexpr Mat WheelShadow = steel(0x15181e,.48f);
constexpr Mat Machined = steel(0xc5cbd0,.23f);
constexpr Mat WheelGunmetal = steel(0x535a64,.31f);
constexpr Mat Bronze = steel(0xb08051,.32f);
constexpr Mat Iron = steel(0xa7a59e,.36f);
constexpr Mat Tread{0x23262a,.80f,0,0,Surface::Rubber};
constexpr Mat Sidewall{0x202328,.64f,0,0,Surface::Rubber};
constexpr Mat Channel{0x0e1013,.84f,0,0,Surface::Rubber};
constexpr Mat Raised{0x303236,.58f,0,0,Surface::Rubber};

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
        const float r=bike ? radius-width*(1-std::cos(slope)) : radius-.003f-.023f*t*t*t*t;
        const float y=bike ? width*std::sin(slope) : width*lerp(.54f,.97f,1.5f*t-.5f*t*t);
        const float sweep=side*treadSweep(bike)*t*(1.4f-.4f*t);
        constexpr float spread=.036f,depth=.0045f;
        for (int i=0;i<=samples;i+=end ? 2 : 1) {
            const int k=i%4;
            const float center=Tau*(i%samples)/samples+sweep;
            const float angle=center+(k==1 ? -spread : k==3 ? spread : 0);
            const V3 out=radial(angle);
            const V3 normal=out*std::cos(slope)+V3{0,std::sin(slope),0};
            const bool groove=k==0 && !end;
            const V3 p=out*r+V3{0,y,0}-normal*(groove ? depth : 0.f);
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

// Mold short groups of ribs into the exposed sidewall. Keep all four edges
// of each sector intact so the surrounding bands share the same seams.
void moldRibs(Geo g,V2 outer,V2 inner,float width,float angle,int count) {
    V3 a=polar(angle,outer.x,outer.y),b=polar(angle,inner.x,inner.y);
    for (int i=0;i<64;++i) {
        const float t=angle+Tau*((i+1)%64)/64;
        const V3 c=polar(t,inner.x,inner.y),d=polar(t,outer.x,outer.y);
        if (i%16<count) {
            const auto crest=[&](float u,float v) {
                V3 p=lerp(lerp(a,d,u),lerp(b,c,u),v);
                p.y=width;
                return p;
            };
            const V3 p=crest(.33f,.10f),q=crest(.48f,.90f);
            const V3 r=crest(.66f,.90f),s=crest(.51f,.10f);
            g.quad(a,b,q,p,Sidewall);
            g.quad(b,c,r,q,Sidewall);
            g.quad(c,d,s,r,Sidewall);
            g.quad(d,a,p,s,Sidewall);
            g.quad(p,q,r,s,Raised);
        } else g.quad(a,b,c,d,Sidewall);
        a=d;
        b=c;
    }
}

bool ceramicBrakes(Model model) {
    return model==Model::P1 || model==Model::MissionS || model==Model::SVJ ||
           model==Model::Peregrine || model==Model::Caldera || model==Model::Tern ||
           model==Model::Gannet || model==Model::Monarch;
}

void tire(Geo g,float radius,float width,float rim,float side,const Spec& s,bool exposed) {
    const bool bike=s.bike;
    if (!bike) {
        const V2 center{radius-.006f,0},slot{radius-.006f,.004f};
        const V2 crown{radius,.007f},edge{radius-.001f,width*.45f};
        const V2 in{radius-.007f,width*.47f},out{radius-.007f,width*.52f};
        band(g,center,slot,Channel);
        band(g,slot,crown,Channel);
        band(g,crown,edge,Tread);
        band(g,edge,in,Channel);
        band(g,in,out,Channel);
        band(g,out,{radius-.003f,width*.54f},Channel);
    }
    shoulder(g,radius,width,side,bike);
    const float angle=side*treadSweep(bike);
    const V2 shoulderEnd=bike ? V2{radius-width*(1-std::cos(radians(75))),width*std::sin(radians(75))}
                              : V2{radius-.026f,width*.97f};
    const bool sport=ceramicBrakes(s.model);
    const float height=shoulderEnd.x-rim;
    const V2 wall{lerp(shoulderEnd.x,rim,.32f),sport ? width-.0006f : width};
    const V2 belt{rim+height*(sport ? .40f : .48f),width-(sport ? .0012f : .001f)};
    const V2 bead{rim,width*.91f};
    band(g,shoulderEnd,wall,Sidewall,64,angle);
    if (exposed || sport) {
        const int count=bike ? 2 : s.model==Model::MissionS ? 4 : sport ? 5 : 3;
        moldRibs(g,wall,belt,width,angle,count);
    } else band(g,wall,belt,Sidewall,64,angle);
    if (sport) {
        const V2 seam{belt.x-.002f,width-.002f};
        const V2 guard{rim+height*.17f,width-.003f};
        band(g,belt,seam,Channel,64,angle);
        band(g,seam,guard,Sidewall,64,angle);
        band(g,guard,{rim+.004f,width-.003f},Raised,64,angle);
        band(g,{rim+.004f,width-.003f},bead,Channel,64,angle);
    } else {
        const V2 ridge{belt.x-.002f,width};
        band(g,belt,ridge,Raised,64,angle);
        band(g,ridge,bead,Sidewall,64,angle);
    }
}

// A narrow belt still carries the load. The shoulder is gone, leaving the
// barrel exposed between the torn belt edge and the rubber on the bead.
void shreddedTire(Geo g,float radius,float w,float rim,float side,bool bike,int phase) {
    const float height=radius-rim;
    const float start=side*treadSweep(bike);
    const Mat ply=rubber(0x413d39);
    const Mat fabric{0x857766,.81f,0,0,Surface::Rubber};
    const Mat cord{0x998d77,.76f};
    const Mat surfaces[]={Tread,Sidewall,ply,Channel,Barrel,Channel,fabric,ply,Sidewall};
    std::array<V3,10> prev{};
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
        // The fabric shows at the torn inner edge of each flap. Pinch
        // this strip out completely between flaps where only stubs remain.
        const float fabricWidth=flap>.32f ? .055f*flap : 0.f;
        const std::array<V3,10> row{
            at(radius,0),at(radius-.001f,.22f),at(belt,edge),
            at(belt-.005f,edge-.03f),at(rim+.002f,edge-.05f),
            at(rim+.002f,.76f),at(torn,.79f+fold),
            at(torn,.79f+fold+fabricWidth),at(torn,.91f+fold),at(rim,.91f)
        };
        if (i) {
            for (std::size_t j=0;j<std::size(surfaces);++j) {
                if (j==6) {
                    // Either end of the fabric may taper to a point.
                    if (prev[j].y!=prev[j+1].y) g.tri(prev[j],prev[j+1],row[j+1],fabric);
                    if (row[j].y!=row[j+1].y) g.tri(prev[j],row[j+1],row[j],fabric);
                } else g.quad(prev[j],prev[j+1],row[j+1],row[j],surfaces[j]);
            }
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

V2 rimLip(Geo g,float rim,float w,float side,const Spec& s,Mat finish,bool failed,bool open) {
    const float angle=side*treadSweep(s.bike);
    const V2 bead{rim,w*.91f},lip{rim-.003f,w*.94f},flat{rim-(open ? .006f : .010f),w*.94f};
    const V2 inset{rim-.015f,w*.89f},bed{rim-.019f,w*.76f};
    const Mat chamfer=s.model==Model::P1 ? WheelGunmetal : Machined;
    band(g,bead,lip,failed ? steel(0x89837a,.52f) : chamfer,64,angle);
    if (failed) {
        // Cut the abrasion into the face itself so it cannot flicker over the finish.
        V3 lastLip{},lastCut{},lastFlat{};
        for (int i=0;i<=64;++i) {
            const float a=angle+Tau*(float(i%64)/64);
            const float wear=sat(.55f+.48f*std::sin(4*a)+.32f*std::cos(13*a));
            const V3 outer=polar(a,lip.x,lip.y),inner=polar(a,flat.x,flat.y);
            const V3 cut=lerp(outer,inner,.09f+.81f*wear);
            if (i) {
                g.quad(lastLip,lastCut,cut,outer,wear>.65f ? steel(0xc6bdb1,.49f) : steel(0x6a6663,.61f));
                g.quad(lastCut,lastFlat,inner,cut,finish);
            }
            lastLip=outer;
            lastCut=cut;
            lastFlat=inner;
        }
    } else band(g,lip,flat,finish,64,angle);
    if (open) return flat;
    band(g,flat,inset,Barrel,64,angle);
    band(g,inset,bed,s.model==Model::MissionS ? WheelShadow : finish,64,angle);
    band(g,bed,{bed.x,0},Barrel,64,angle);
    return bed;
}

void valve(Geo g,float rim,float w,float a) {
    const V3 root=polar(a,rim-.012f,.89f*w);
    const V3 tip=polar(a,rim-.029f,.91f*w);
    g.tube(root,tip,.004f,WheelShadow,8);
    g.tube(lerp(root,tip,.68f),tip-radial(a)*.002f,.0048f,Machined,8);
}

// Each sector is pierced all the way through. The two adjacent sectors
// alternate drill radii so their cooling passages cover separate wear tracks.
void rotor(Geo g,float inner,float outer,float y,float thickness,int sectors,bool ceramic=false) {
    const Mat track=ceramic ? steel(0x77736e,.48f) : Iron;
    const Mat margin=ceramic ? steel(0x494542,.56f) : steel(0x74685d,.47f);
    const V3 axis{0,1,0};
    const V3 depth=axis*thickness;
    const float mid=(inner+outer)*.5f;
    // Match the pad depths in the fixed calipers, leaving the inner
    // margin unswept and both drill rows fully inside the friction track.
    const float root=outer-(thickness>.01f ? .048f : .033f),lip=outer-.003f;
    const int steps=2*sectors;
    const auto direction=[&](int k) { return radial(Tau*(float(k%steps)/steps)); };
    for (int i=0;i<sectors;++i) {
        const V3 a=direction(2*i),b=direction(2*i+1),c=direction(2*i+2);
        const V3 rays[]={a,b,c,c,c,b,a,a};
        const float frontR[]={root,root,root,mid,lip,lip,lip,mid};
        const float backR[]={inner,inner,inner,mid,outer,outer,outer,mid};
        const V3 center=axis*y+b*lerp(root,lip,i%2 ? .69f : .31f);
        const V3 tangent=cross(b,axis);
        // Share both planar rings and smooth the bore, retaining a hard
        // break where the drill meets the swept face.
        std::array<std::uint32_t,8> front{},back{},entry{},exit{},nearWall{},farWall{};
        for (int k=0;k<8;++k) {
            const V2 d=dir((k-3)*Pi*.25f);
            const V3 drill=tangent*d.x+b*d.y;
            const V3 q=center+drill*.004f;
            const auto vertex=[&](V3 pos,V3 normal,Mat mat) {
                return g.vertex(pos,normal,{pos.x,pos.z},mat);
            };
            front[k]=vertex(axis*y+rays[k]*frontR[k],axis,track);
            back[k]=vertex(axis*(y-thickness)+rays[k]*backR[k],-axis,track);
            entry[k]=vertex(q,axis,track);
            exit[k]=vertex(q-depth,-axis,track);
            nearWall[k]=vertex(q,-drill,WheelShadow);
            farWall[k]=vertex(q-depth,-drill,WheelShadow);
        }
        for (int k=0;k<8;++k) {
            const int n=(k+1)%8;
            g.face(front[k],front[n],entry[n]);
            g.face(front[k],entry[n],entry[k]);
            g.face(back[n],back[k],exit[k]);
            g.face(back[n],exit[k],exit[n]);
            g.face(nearWall[k],nearWall[n],farWall[n]);
            g.face(nearWall[k],farWall[n],farWall[k]);
        }
    }
    // The pad stops short of the tempered margins. Join the unswept
    // edges directly to the friction ring without a second skin.
    band(g,{outer,y-thickness},{outer,y-.0007f},margin,steps);
    band(g,{outer,y-.0007f},{lip,y},ceramic ? WheelGunmetal : Machined,steps);
    band(g,{root,y},{inner,y},margin,steps);
    band(g,{inner,y},{inner,y-thickness},Barrel,steps);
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
// A zero depth joins two mirrored halves at the center plane without a back face.
template<int slices=2>
void blade(Geo g,float base,float hand,std::initializer_list<std::array<float,4>> stations,
           float depth,Mat face,Mat bevel,Mat flank,bool closeTip=false,float flute=0) {
    std::array<V3,4+2*slices> prev{},section{};
    bool first=true;
    for (const auto& [r,sweep,span,y] : stations) {
        const float a=base+hand*sweep;
        const float cut=std::min(.004f/r,.32f*span);
        int n=0;
        const float back=depth==0 ? 0 : y-depth;
        section[n++]=polar(a-span,r,back);
        section[n++]=polar(a-span,r,y-.004f);
        for (int j=0;j<=slices;++j) {
            const float t=2.f*j/slices-1;
            const float crown=.0015f*(1-t*t)-flute*sat(1-2*std::abs(t));
            section[n++]=polar(a+(span-cut)*t,r,y+crown);
        }
        section[n++]=polar(a+span,r,y-.004f);
        for (int j=slices;j>0;--j)
            section[n++]=polar(a+span*(2.f*j/slices-1),r,back);
        if (!first) {
            const int sides=depth==0 ? n-slices : n;
            for (int j=0;j<sides;++j) {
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
    if (model==Model::SVJ || model==Model::Vesper || dial ||
        model==Model::Peregrine || model==Model::Gannet || model==Model::Monarch ||
        model==Model::Caldera || model==Model::Tern) {
        const bool svj=model==Model::SVJ;
        const Mat lock=svj ? steel(0x34363a,.26f) : dial ? WheelGunmetal :
                       model==Model::Caldera ? steel(0xd67237) :
                       model==Model::Monarch ? steel(0xd7a079) : Machined;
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
    if (model==Model::Stingray) {
        boltCircle(g,.060f,y,5,.009f,Machined,Pi/5);
        g.cone({0,y-.001f,0},{0,y+.005f,0},.036f,.033f,WheelShadow,32);
        band(g,{.034f,y+.004f},{.031f,y+.006f},Machined,32);
        g.cone({0,y+.004f,0},{0,y+.007f,0},.031f,.027f,finish,32);
        return;
    }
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

// The Z51 iron disc has smooth swept faces with a vented perimeter.
// Leave the cooling passages open between the two cheeks.
void stingrayDisc(Geo g,float inner,float outer,float y) {
    const Mat oxidized=steel(0x665d55,.53f);
    const float root=outer-.048f;
    band(g,{outer,y-.007f},{outer,y-.001f},oxidized);
    band(g,{outer,y-.001f},{outer-.002f,y},Machined);
    band(g,{outer-.002f,y},{root,y},Iron);
    band(g,{root,y},{inner,y},oxidized);
    band(g,{inner,y},{inner,y-.024f},Barrel);
    band(g,{inner,y-.024f},{outer,y-.024f},Iron);
    band(g,{outer,y-.024f},{outer,y-.017f},oxidized);
    band(g,{outer,y-.017f},{root,y-.017f},WheelShadow);
    band(g,{root,y-.017f},{root,y-.007f},WheelShadow);
    band(g,{root,y-.007f},{outer,y-.007f},WheelShadow);
    for (int i=0;i<48;++i) {
        const float a=Tau*i/48;
        Geo vane=g.local(polar(a,outer-.010f,y-.012f),0,a);
        vane.box({}, {.018f,.0105f,.004f},oxidized);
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
    if (model==Model::Stingray) stingrayDisc(g,inner,outer,disc);
    else rotor(g,inner,outer,disc,.024f,36,ceramicBrakes(model));
    annulus(g,.067f,inner+.001f,disc-.002f,.018f,WheelGunmetal,Barrel);
    boltCircle(g,inner-.013f,disc-.002f,10,.005f,Bronze);
    carHub(g,model,hub,finish);

    switch (model) {
    case Model::Stingray: {
        // Each recessed graphite heel splits into two diamond-cut arms.
        // The machined lands turn back into the lip at the outer knuckle.
        const Mat turned=steel(0xd8dadd,.21f);
        const Mat bevel=steel(0x858e99,.26f);
        for (int i=0;i<5;++i) {
            const float a=i*Tau/5;
            blade<4>(g,a,1,{
                {.065f,0,.426f,hub-.004f},{.080f,0,.327f,hub+.004f},
                {.109f,0,.224f,hub+.007f}},
                .026f,turned,bevel,finish,true,.006f);
            for (float branch : {-1.f,1.f}) {
                blade(g,a,branch,{
                    {.102f,.117f,.111f,hub+.005f},{.118f,.136f,.091f,hub+.009f},
                    {.159f,.213f,.061f,y+.003f},{edge-.023f,.268f,.045f,y+.003f},
                    {edge-.003f,.284f,.054f,width*.93f},
                    {rim-.006f,.287f,.068f,width*.94f-.001f}},
                    .024f,turned,bevel,finish,true);
            }
        }
        break;
    }
    case Model::Gannet:
        // Seven swept wishbones. Each short heel carries a yellow witness mark.
        for (int i=0;i<7;++i) {
            const float a=i*Tau/7;
            blade<4>(g,a,hand,{
                {.061f,0,.320f,hub-.003f},{.089f,.023f,.182f,hub+.004f},
                {.124f,.045f,.123f,lerp(hub,y,.52f)},{edge-.021f,.247f,.052f,y+.003f},
                {edge,.284f,.074f,y}},
                .022f,finish,Machined,Barrel,false,.004f);
            blade(g,a,hand,{
                {.092f,-.051f,.084f,hub},{.148f,-.115f,.055f,lerp(hub,y,.73f)},
                {edge,-.148f,.046f,y}},
                .018f,WheelGunmetal,Machined,Barrel);
            band(g,{rim-.004f,.94f*width+.001f},{rim-.009f,.94f*width+.001f},
                 lacquer(0xffd535),3,a+hand*.284f-.052f,.104f);
        }
        break;
    case Model::Monarch: {
        // Pairs of satin copper ribs fold away from the diamond-cut rim.
        const Mat copper=steel(0xdfa984,.25f);
        for (int i=0;i<10;++i) {
            const float a=i*Tau/10;
            for (float branch : {-1.f,1.f}) {
                blade(g,a,branch,{
                    {.066f,.115f,.111f,hub-.002f},{.103f,.084f,.061f,hub+.002f},
                    {.167f,.079f,.036f,lerp(hub,y,.53f)},
                    {edge-.023f,.144f,.024f,y+.004f},{edge,.184f,.046f,y}},
                    .018f,branch>0 ? finish : copper,Machined,WheelShadow);
            }
        }
        band(g,{edge,y},{edge-.006f,y+.001f},copper);
        band(g,{edge-.006f,y+.001f},{edge-.008f,y-.008f},Barrel);
        break;
    }
    case Model::Peregrine:
        for (int i=0;i<9;++i) {
            const float a=i*Tau/9;
            blade(g,a,hand,{
                {.063f,0,.272f,hub-.004f},{.096f,-.066f,.128f,hub+.003f},
                {.149f,-.146f,.068f,y-.006f},{edge,-.206f,.040f,y}},
                .023f,finish,Machined,Barrel);
            blade(g,a,hand,{
                {.122f,-.075f,.049f,lerp(hub,y,.44f)},
                {.164f,.022f,.033f,y-.009f},{edge,.105f,.043f,y-.002f}},
                .018f,finish,steel(0xc6ab81),Barrel);
        }
        break;
    case Model::Caldera: {
        // Fluted carbon webs meet a deep cooling shroud with a machined throat.
        const Mat carbon=steel(0x31343b,.42f);
        for (int i=0;i<6;++i) {
            const float a=i*Tau/6;
            blade<6>(g,a,hand,{
                {.062f,0,.365f,hub-.002f},{.100f,-.069f,.206f,hub+.004f},
                {.143f,-.192f,.123f,lerp(hub,y,.68f)},{edge-.044f,-.310f,.122f,y-.003f},
                {edge-.029f,-.346f,.174f,y-.002f}},
                .024f,finish,Machined,WheelShadow,false,.006f);
        }
        annulus(g,edge-.035f,edge+.002f,y+.003f,.018f,carbon,Barrel,64);
        band(g,{edge-.035f,y+.003f},{edge-.040f,y-.002f},Machined);
        band(g,{edge-.040f,y-.002f},{edge-.040f,y-.015f},Barrel);
        band(g,{edge-.040f,y-.015f},{edge-.035f,y-.015f},WheelShadow);
        band(g,{edge-.009f,y+.004f},{edge-.014f,y+.004f},lacquer(0xe9642a));
        for (int i=0;i<3;++i)
            band(g,{edge-.018f,y+.004f},{edge-.028f,y+.004f},steel(0xf1ede5),3,i*.085f,.048f);
        break;
    }
    case Model::Tern:
        // Five open trusses scalloped out to the flange.
        for (int i=0;i<5;++i) {
            const float a=i*Tau/5;
            blade<4>(g,a,hand,{
                {.064f,0,.349f,hub-.003f},{.106f,.067f,.152f,hub+.004f},
                {.179f,.205f,.065f,y+.003f},{edge,.241f,.086f,y}},
                .022f,finish,Machined,Barrel,false,.004f);
            blade(g,a,hand,{
                {.086f,-.088f,.098f,hub-.001f},{.137f,-.281f,.067f,lerp(hub,y,.51f)},
                {edge-.031f,-.368f,.045f,y-.001f},{edge,-.373f,.074f,y}},
                .019f,finish,steel(0x82d7c7),Barrel);
            blade(g,a,hand,{{.133f,-.272f,.044f,y-.009f},{.183f,.181f,.042f,y-.006f}},
                  .015f,WheelGunmetal,Machined,Barrel);
        }
        break;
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
    default: break;
    }
}

void bikeDisc(Geo g,bool front) {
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

// Slotted wheel-speed ring carried on the right hub, outside the rotor spider.
void goldWingEncoder(Geo g,float y) {
    constexpr Mat satin=steel(0x85888a,.39f);
    annulus(g,.038f,.048f,y,.002f,satin,Barrel,40);
    annulus(g,.056f,.059f,y,.002f,satin,Barrel,80);
    for (int i=0;i<40;++i) {
        const float a=Tau*i/40;
        Geo tooth=g.local(polar(a,.052f,y-.001f),0,a);
        tooth.box({}, {.009f,.0018f,.004f},satin);
    }
    boltCircle(g,.043f,y,6,.003f,Machined);
}

void spokedWheel(Geo g,float rim,bool front,Model model,Mat finish) {
    const bool touring=model==Model::GoldWing;
    const float half=front ? (touring ? .058f : .062f) : .079f;
    g.tube({0,-half,0},{0,half,0},.041f,Barrel,32);
    for (float side : {-1.f,1.f}) {
        Geo face=wheelSide(g,side);
        if (front || side>0) bikeDisc(face,front);
        if (touring) {
            if (side>0) goldWingEncoder(face,half+.001f);
            face.cone({0,half-.001f,0},{0,half+.002f,0},.036f,.030f,WheelGunmetal,32);
            face.tube({0,half+.001f,0},{0,half+.005f,0},.021f,Machined,12);
            face.tube({0,half+.004f,0},{0,half+.006f,0},.014f,WheelShadow,16);
            band(face,{.056f,0},{.056f,.016f},Barrel,40);
            band(face,{.056f,.016f},{.047f,.028f},Barrel,40);
            band(face,{.047f,.028f},{.040f,.028f},WheelGunmetal,40);
            // Both faces trace the same swept casting through the center plane.
            // The rear widens towards the bead, clear of the single right disc.
            const float lip=front ? .024f : .036f;
            for (int i=0;i<10;++i) {
                blade(face,side*Tau*i/10,side,{
                    {.038f,0,.280f,.023f},{.069f,.040f,.156f,.020f},
                    {.112f,.117f,.078f,.017f},{.157f,.184f,.052f,.016f},
                    {rim-.034f,.220f,.048f,lip-.005f},{rim-.015f,.229f,.077f,lip}},
                    0,steel(0x41464c,.30f),WheelGunmetal,Barrel);
            }
            continue;
        }
        face.cone({0,half-.001f,0},{0,half+.004f,0},.037f,.028f,WheelGunmetal,24);
        face.tube({0,half+.003f,0},{0,half+.010f,0},.019f,Machined,12);
        face.tube({0,half+.009f,0},{0,half+.011f,0},.012f,WheelShadow,12);
        const Mat stripe=model==Model::Kite ? lacquer(0xd4322b) : steel(0xdfaa4e);
        band(face,{rim-.004f,front ? .057f : .085f},{rim-.008f,front ? .057f : .085f},stripe);
    }
    if (touring) return;
    if (model==Model::Brontide) {
        // Both faces have machined roots, including the exposed chain side.
        for (float side : {-1.f,1.f}) {
            Geo face=wheelSide(g,side);
            band(face,{.051f,.015f},{.044f,.025f},finish,40);
            band(face,{.044f,.025f},{.040f,.025f},Bronze,40);
            band(face,{rim-.019f,.027f},{rim-.024f,.023f},WheelGunmetal);
            band(face,{rim-.024f,.023f},{rim-.024f,0},Barrel);
        }
        for (int i=0;i<5;++i) {
            const float a=i*Tau/5;
            blade<4>(g,a,1,{
                {.035f,0,.474f,.022f},{.080f,0,.211f,.019f},{.127f,0,.119f,.016f}},
                .036f,finish,Bronze,Barrel,true,.004f);
            for (float branch : {-1.f,1.f})
                blade(g,a,branch,{
                    {.109f,.065f,.067f,.016f},{.156f,.179f,.055f,.015f},
                    {rim-.015f,.316f,.057f,.021f}},
                    .034f,finish,Bronze,Barrel);
        }
        return;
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

// Mill the slots into the annular face itself. The outer and inner contours
// keep all 64 rim samples so neither seam breaks when the wheel spins.
void stator(Geo g,V2 outer,V2 inner,float angle,int group,float skew,Mat finish) {
    const Mat casing=steel(mixColor(Barrel.color,finish.color,.21f),.31f);
    V3 a=polar(angle,outer.x,outer.y),b=polar(angle,inner.x,inner.y);
    for (int i=0;i<64;++i) {
        const float t=angle+Tau*((i+1)%64)/64;
        const V3 c=polar(t,inner.x,inner.y),d=polar(t,outer.x,outer.y);
        const int k=i%group;
        if (k<group/2) {
            const auto at=[&](float u,float v) {
                return lerp(lerp(a,d,u),lerp(b,c,u),v);
            };
            const float end=.84f-.32f*k/(group/2);
            const V3 p=at(.25f-skew,.16f),q=at(.31f+skew,end);
            const V3 r=at(.69f+skew,end),s=at(.75f-skew,.16f);
            g.quad(a,b,q,p,casing);
            g.quad(b,c,r,q,Barrel);
            g.quad(c,d,s,r,casing);
            g.quad(d,a,p,s,casing);
            const V3 cut{0,.004f,0};
            g.quad(p,q,q-cut,p-cut,WheelGunmetal);
            g.quad(q,r,r-cut,q-cut,finish);
            g.quad(r,s,s-cut,r-cut,WheelShadow);
            g.quad(s,p,p-cut,s-cut,WheelShadow);
            g.quad(p-cut,q-cut,r-cut,s-cut,steel(0x090d12,.55f));
        } else {
            // A shallow turned step continues around each blank between slot banks.
            const float u=float(k-group/2)/(group/2);
            const float v=float(k+1-group/2)/(group/2);
            const auto rail=[](V3 high,V3 low,float x) {
                return lerp(high,low,.28f+.32f*x) + V3{0,.0025f*std::sin(Pi*x),0};
            };
            const V3 p=rail(a,b,u),q=rail(d,c,v);
            g.quad(a,p,q,d,casing);
            g.quad(p,b,c,q,WheelShadow);
        }
        a=d;
        b=c;
    }
}

// The turning shell runs from the bead to the bore in one section. The two
// light guides wrap over the edges so they also read at a grazing angle.
void ringFace(Geo g,const Spec& s,V2 lip,float side,bool front,Mat finish,
              Mat ribbon,Mat guide,int group,float skew) {
    const bool bike=s.bike;
    const float radius=front ? s.frontRadius : s.rearRadius;
    const bool brake=bike && (side<0)==front;
    const float angle=side*treadSweep(bike);
    const float rotorEdge=.62f*radius;
    const float bore=bike ? rotorEdge-.050f : radius*(s.model==Model::Parallax ? .575f : .55f);
    const float face=bike ? (front ? .030f : .041f) : lip.y-.009f;
    const float lightEdge=bike ? rotorEdge+.023f : lip.x-(s.model==Model::Meridian ? .015f : .020f);
    V2 last=lip;
    const auto to=[&](float r,float y,Mat m) {
        band(g,last,{r,y},m,64,angle);
        last={r,y};
    };
    // Aster's larger front flange leaves room for an ivory land outside the optic.
    if (s.model==Model::Aster && front) {
        to(lip.x-.006f,lip.y,finish);
        to(lip.x-.009f,lip.y-.001f,Machined);
    }
    to(last.x-.002f,lip.y-.002f,WheelShadow);
    to(lightEdge+.002f,lip.y-.002f,ribbon);
    to(lightEdge,lip.y-.005f,ribbon);
    if (bike) {
        to(lightEdge,lip.y-.010f,WheelGunmetal);
        to(lightEdge+.002f,lip.y-.012f,finish);
    }
    to(lightEdge,face,WheelShadow);
    to(lightEdge-.004f,face-.003f,finish);

    if (brake) {
        // Keep the 6 mm disc centered in the fixed caliper slot. Mount it
        // only on the innermost 7 mm so the pads and bridge stay clear.
        const float y=front ? .059f : .070f;
        rotor(g,bore+.007f,rotorEdge,y,.006f,32,true);
        to(bore+.008f,face-.003f,Barrel);
        to(bore+.008f,y-.001f,WheelGunmetal);
        to(bore+.002f,y-.001f,guide);
        to(bore,y-.004f,Machined);
    } else {
        const V2 foot{bore+.020f,face-.006f};
        stator(g,last,foot,angle,group,side*skew,finish);
        last=foot;
        to(bore+.017f,face,finish);
        to(bore+.014f,face,Machined);
        to(bore+.012f,face-.004f,WheelShadow);
        to(bore+.005f,face-.004f,guide);
        to(bore+.002f,face-.007f,guide);
        to(bore,face-.009f,finish);
    }
    // Annular bearing races. The stationary bike bearing ends 6 mm inside
    // this surface, even when the tire has lost its entire shoulder.
    if (!bike) {
        to(bore,face-.023f,WheelGunmetal);
        to(bore+.004f,face-.027f,WheelShadow);
        to(bore+.004f,face-.036f,finish);
        to(bore+.007f,face-.039f,WheelShadow);
        to(bore+.007f,.033f,Barrel);
        to(bore+.003f,.025f,WheelGunmetal);
    }
    to(bore,.016f,Barrel);
    to(bore+.002f,.013f,Machined);
    to(bore+.002f,.007f,WheelShadow);
    to(bore,.005f,finish);
    to(bore,0,WheelGunmetal);
}

} // namespace

float failedRadius(const Spec& s,bool front) {
    const float radius=front ? s.frontRadius : s.rearRadius;
    return radius-std::min(radius*(s.bike ? .14f : .17f),s.bike ? .045f : .074f);
}

void wheel(Geo g,const Spec& s,bool front,bool left,bool failed) {
    const float radius=front ? s.frontRadius : s.rearRadius;
    float width=s.bikeSection(front);
    float rim=.216f;
    Mat finish=WheelGunmetal;
    // Nominal diameter is measured at the bead seat, below the outer flange.
    const auto flange=[](float inches) { return inches*.0127f+.010f; };
    Mat ribbon,guide;
    int group=0;
    float skew=0;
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
        ribbon=lit(0xff6357,3.5f); guide=lit(0xff9983,2.4f);
        group=8; skew=.18f;
        break;
    case Model::Kite: break;
    case Model::Wraith:
        rim=front ? .238f : .247f;
        finish=steel(0xb6a389,.29f);
        ribbon=lit(0x12dfff,3.8f); guide=lit(0x60f3ff,2.1f);
        group=8; skew=.16f;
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
    case Model::Gannet:
        width=front ? .133f : .164f;
        rim=flange(front ? 20 : 21);
        finish=steel(0x484b54,.24f);
        break;
    case Model::Monarch:
        width=front ? .140f : .163f;
        rim=flange(front ? 21 : 22);
        finish=steel(0x978578,.25f);
        break;
    case Model::Relay:
        width=front ? .137f : .162f;
        rim=flange(front ? 21 : 22);
        finish=steel(0xb3cbda,.23f);
        ribbon=lit(0xd6f7ff,2.8f); guide=lit(0x18dfff,3.2f);
        group=8; skew=-.04f;
        break;
    case Model::Peregrine:
        width=front ? .133f : .164f;
        rim=flange(front ? 19 : 20);
        finish=steel(0x877970,.27f);
        break;
    case Model::Caldera:
        width=front ? .134f : .166f;
        rim=flange(front ? 20 : 21);
        finish=steel(0x656970,.26f);
        break;
    case Model::Meridian:
        width=front ? .140f : .171f;
        rim=flange(front ? 21 : 22);
        finish=steel(0xd8b27b,.24f);
        ribbon=lit(0xffdc95,2.7f); guide=lit(0xffb763,1.9f);
        group=16; skew=.12f;
        break;
    case Model::Tern:
        width=front ? .126f : .156f;
        rim=flange(front ? 19 : 20);
        finish=steel(0x45565c,.23f);
        break;
    case Model::Parallax:
        width=front ? .141f : .174f;
        rim=flange(front ? 21 : 22);
        finish=steel(0x645580,.23f);
        ribbon=lit(0x9a40ff,4.3f); guide=lit(0xc9aaff,2.6f);
        group=4; skew=-.21f;
        break;
    case Model::Marlin:
        rim=flange(front ? 19 : 20);
        finish=steel(0xcc8050,.24f);
        ribbon=lit(0x2778ff,4.2f); guide=lit(0xffac38,3.2f);
        group=16; skew=-.20f;
        break;
    case Model::Aster:
        rim=flange(19);
        finish=steel(0xe3e0ce,.23f);
        ribbon=lit(0x3defa1,3.1f); guide=lit(0xc1ffe0,2.2f);
        group=4; skew=.03f;
        break;
    case Model::Brontide:
        rim=flange(17);
        finish=steel(0x514c48,.27f);
        break;
    case Model::Stingray:
        width=front ? .1225f : .1525f;
        rim=flange(front ? 19 : 20);
        finish=steel(0x363b43,.27f);
        break;
    case Model::GoldWing:
        rim=flange(front ? 18 : 16);
        finish=steel(0x9fa6ac,.24f);
        break;
    }
    const bool open=group!=0;
    const float hand=left ? -1.f : 1.f;
    for (float side : {-1.f,1.f}) {
        Geo face=wheelSide(g,side);
        if (failed) {
            const int phase=(front ? 4 : 0)+(left ? 2 : 0)+(side>0 ? 1 : 0);
            shreddedTire(face,failedRadius(s,front),width,rim,side,s.bike,phase);
        } else tire(face,radius,width,rim,side,s,s.bike || side==hand);
        const V2 lip=rimLip(face,rim,width,side,s,finish,failed,open);
        if (open) ringFace(face,s,lip,side,front,finish,ribbon,guide,group,skew);
    }
    if (open) return;
    const Geo face=wheelSide(g,s.bike ? 1.f : hand);
    valve(face,rim,width,s.model==Model::P1 ? 0.f : s.model==Model::MissionS ? Pi/5 : .51f);
    if (!s.bike) carFace(face,s.model,radius,rim,width,hand,front,finish);
    else spokedWheel(g,rim,front,s.model,finish);
}

} // namespace night

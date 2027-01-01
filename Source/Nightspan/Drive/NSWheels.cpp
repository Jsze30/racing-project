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
void shoulder(Geo g,float radius,float width,float side,const Spec& s,bool trail) {
    constexpr int samples=128;
    const bool bike=s.bike,slick=s.model==Model::H2R;
    const float spread=trail ? .029f : .036f,depth=trail ? .0075f : .0045f;
    const int rows=bike ? 5 : 4;
    std::array<std::uint32_t,samples+1> last{},row{};
    for (int j=0;j<=rows;++j) {
        const float t=float(j)/rows;
        const bool end=j==0 || j==rows;
        const float slope=bike ? radians(75)*t : radians(65)*t*t;
        const float r=bike ? radius-width*(1-std::cos(slope)) : radius-.003f-.023f*t*t*t*t;
        const float y=bike ? width*std::sin(slope) : width*lerp(.54f,.97f,1.5f*t-.5f*t*t);
        const float sweep=side*treadSweep(bike)*t*(1.4f-.4f*t);
        for (int i=0;i<=samples;i+=end ? 2 : 1) {
            const int k=i%4;
            const float center=Tau*(i%samples)/samples+sweep;
            const float angle=center+(k==1 ? -spread : k==3 ? spread : 0);
            const V3 out=radial(angle);
            const V3 normal=out*std::cos(slope)+V3{0,std::sin(slope),0};
            const bool groove=!slick && k==0 && !end;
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
           model==Model::Gannet || model==Model::Monarch ||
           model==Model::Chiron || model==Model::Jesko || model==Model::Huayra ||
           model==Model::LaFerrari || model==Model::Nevera || model==Model::Valkyrie ||
           model==Model::AMGOne || model==Model::Revuelto || model==Model::FordGT ||
           model==Model::GT3RS || model==Model::GTR || model==Model::LFA;
}

void tire(Geo g,float radius,float width,float rim,float side,const Spec& s,bool exposed) {
    const bool bike=s.bike;
    const bool trail=s.model==Model::RAV4 || s.model==Model::Alder;
    if (!bike) {
        const float depth=trail ? .009f : .007f;
        const V2 edge{radius-.001f,width*.45f};
        const V2 in{radius-depth,width*.47f},out{radius-depth,width*.52f};
        if (everyday(s.model)) {
            // A continuous center rib with two drainage channels on either side.
            const V2 crown{radius,.16f*width},inner{radius-depth,.18f*width},outer{radius-depth,.23f*width};
            const V2 rib{radius,.25f*width};
            band(g,{radius,0},crown,Tread);
            band(g,crown,inner,Channel);
            band(g,inner,outer,Channel);
            band(g,outer,rib,Channel);
            band(g,rib,edge,Tread);
        } else {
            const V2 center{radius-.006f,0},slot{radius-.006f,.004f},crown{radius,.007f};
            band(g,center,slot,Channel);
            band(g,slot,crown,Channel);
            band(g,crown,edge,Tread);
        }
        band(g,edge,in,Channel);
        band(g,in,out,Channel);
        band(g,out,{radius-.003f,width*.54f},Channel);
    }
    shoulder(g,radius,width,side,s,trail);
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

V2 rimLip(Geo g,float rim,float w,float side,const Spec& s,Mat finish,Mat chamfer,bool failed,bool open) {
    const float angle=side*treadSweep(s.bike);
    // Overlap the rotating tire by more than the 64-sided bead's 0.35 mm sag.
    const V2 bead{rim+(open ? .0006f : 0.f),w*.91f},lip{rim-.003f,w*.94f},flat{rim-(open ? .006f : .010f),w*.94f};
    const V2 inset{rim-.015f,w*.89f},bed{rim-.019f,w*.76f};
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
    } else if (s.model==Model::M1000RR) {
        // Two opposing tricolor decals share the lip's angular samples.
        for (int i=0;i<2;++i) {
            const float a=angle+i*Pi;
            band(g,lip,flat,steel(0x7ebbe6),2,a,Tau/32);
            band(g,lip,flat,lacquer(0x264198),2,a+Tau/32,Tau/32);
            band(g,lip,flat,lacquer(0xde303c),2,a+2*Tau/32,Tau/32);
            band(g,lip,flat,finish,26,a+3*Tau/32,26*Tau/64);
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
    if (model==Model::Model3) {
        // The aerodynamic cover hides the lug wells under a flush central disc.
        g.cone({0,y-.001f,0},{0,y+.010f,0},.069f,.063f,finish,40);
        band(g,{.064f,y+.010f},{.037f,y+.012f},finish,40);
        band(g,{.037f,y+.012f},{.033f,y+.011f},WheelShadow,40);
        g.cone({0,y+.010f,0},{0,y+.013f,0},.034f,.032f,WheelGunmetal,32);
        return;
    }
    if (model==Model::F40 || model==Model::McLarenF1) {
        const Mat nut=model==Model::F40 ? Machined : WheelGunmetal;
        g.cone({0,y-.001f,0},{0,y+.004f,0},.053f,.046f,Barrel,32);
        g.cone({0,y+.003f,0},{0,y+.017f,0},.042f,.038f,nut,6);
        g.tube({0,y+.016f,0},{0,y+.019f,0},.023f,WheelShadow,24);
        band(g,{.022f,y+.0195f},{.017f,y+.020f},nut,24);
        return;
    }
    if (model==Model::Jesko || model==Model::Huayra || model==Model::LaFerrari ||
        model==Model::Valkyrie || model==Model::AMGOne || model==Model::GT3RS ||
        model==Model::SVJ || model==Model::Vesper || dial ||
        model==Model::Peregrine || model==Model::Gannet || model==Model::Monarch ||
        model==Model::Caldera || model==Model::Tern) {
        const bool svj=model==Model::SVJ;
        const Mat lock=model==Model::GT3RS ? Barrel : svj ? steel(0x34363a,.26f) : dial ? WheelGunmetal :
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
        const Mat ring=model==Model::Jesko ? lacquer(0xe2bd47) : dial ? Machined : finish;
        band(g,{.027f,y+.016f},{.024f,y+.0175f},ring,32);
        if (model==Model::LaFerrari)
            g.tube({0,y+.016f,0},{0,y+.018f,0},.022f,lacquer(0xffc526),32);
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
    const int lugs=model==Model::Headland ? 6 : 5;
    boltCircle(g,everyday(model) ? .057f : .051f,y,lugs,p1 ? .010f : .009f,p1 ? Barrel : Machined,Pi/lugs);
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

// Smooth iron faces on a solid rear disc or two cheeks with open cooling passages.
void ironDisc(Geo g,float inner,float outer,bool vented) {
    const Mat oxidized=steel(0x665d55,.53f);
    const float thickness=vented ? .024f : .010f;
    const float y=.030f+.5f*thickness,root=outer-.048f;
    band(g,{outer,y-(vented ? .007f : thickness)},{outer,y-.001f},oxidized);
    band(g,{outer,y-.001f},{outer-.002f,y},Machined);
    band(g,{outer-.002f,y},{root,y},Iron);
    band(g,{root,y},{inner,y},oxidized);
    band(g,{inner,y},{inner,y-thickness},Barrel);
    band(g,{inner,y-thickness},{outer,y-thickness},Iron);
    if (!vented) return;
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

void carFace(Geo middle,Geo g,const Spec& s,float rim,float width,float hand,bool front,Mat finish) {
    const Model model=s.model;
    const float edge=rim-.014f;
    const float y=width*.88f;
    // The fixed caliper and bosses stop 66 mm from the wheel center plane.
    // Keep the shallowest front web above them, and dish the wide rears.
    const float hub=everyday(model) ? width*.82f : model==Model::MissionS ? width*.94f-.019f :
                    std::max(.099f,y-(model==Model::Alba ? .009f : front ? .024f : .036f));
    const float outer=s.brakeDiscRadius(front);
    if (everyday(model)) {
        // A one-piece hat rises from the unswept margin into the hub.
        const float inner=outer-.052f;
        ironDisc(middle,inner,outer,front || model==Model::Model3 || model==Model::Headland);
        band(middle,{inner+.001f,.033f},{inner-.002f,.054f},WheelGunmetal);
        band(middle,{inner-.002f,.054f},{.072f,.057f},Barrel);
    } else {
        constexpr float disc=.042f;
        const float inner=outer-.060f;
        if (model==Model::Stingray) ironDisc(middle,inner,outer,true);
        else rotor(middle,inner,outer,disc,.024f,36,ceramicBrakes(model));
        annulus(middle,.067f,inner+.001f,disc-.002f,.018f,WheelGunmetal,Barrel);
        boltCircle(middle,inner-.013f,disc-.002f,10,.005f,Bronze);
    }
    carHub(middle,model,hub,finish);

    // Half-spans are angles. A narrow waist leaves the brake face visible
    // even on the ten-spoke forgings. Sweep follows the outboard face.
    const auto solid=[&](int count,float root,float waist,float tip,float sweep,Mat cut,float flute) {
        for (int i=0;i<count;++i)
            blade<4>(g,hand*Tau*i/count,hand,{
                {.064f,0,root,hub-.004f},{.098f,.15f*sweep,root*.54f,hub+.004f},
                {edge*.69f,.63f*sweep,waist,lerp(hub,y,.76f)},
                {edge-.019f,sweep,tip*.70f,y+.002f},{edge,sweep,tip,y}},
                .022f,finish,cut,Barrel,false,flute);
    };
    const auto splitSpokes=[&](int count,float knee,float spread,float sweep,float span,Mat cut) {
        for (int i=0;i<count;++i) {
            const float a=hand*Tau*i/count;
            const float rise=lerp(hub,y,.38f);
            blade(g,a,hand,{
                {.064f,0,span*4.8f,hub-.003f},{.084f,.1f*sweep,span*3.4f,hub+.003f},
                {knee,.25f*sweep,span*2.2f,rise}},.023f,finish,cut,Barrel,true);
            for (float sign : {-1.f,1.f}) {
                const float tip=sweep+sign*spread;
                blade(g,a,hand,{
                    {knee-.012f,.20f*sweep+sign*span,span*1.23f,rise-.003f},
                    {knee+.014f,.38f*sweep+sign*(span+.041f),span,rise+.004f},
                    {edge-.025f,tip*.94f,span*.67f,y+.002f},{edge,tip,span,y}},
                    .018f,finish,cut,WheelShadow);
            }
        }
    };

    switch (model) {
    case Model::Civic:
        // Five gloss-black forks with a narrow highlight down each edge.
        splitSpokes(5,.103f,.249f,.026f,.093f,steel(0x51565f,.18f));
        break;
    case Model::RAV4:
        // Diamond-cut shoulders turn out sharply from a recessed graphite web.
        for (int i=0;i<5;++i) {
            const float a=i*Tau/5;
            blade<4>(g,a,1,{
                {.065f,0,.423f,hub-.004f},{.090f,0,.354f,hub+.003f},
                {.133f,0,.276f,y-.006f},{.151f,0,.245f,y-.012f}},
                .021f,finish,WheelGunmetal,Barrel,true,.006f);
            for (float branch : {-1.f,1.f})
                blade<4>(g,a,branch,{
                    {.081f,.211f,.095f,hub+.001f},{.111f,.222f,.082f,y+.003f},
                    {.158f,.247f,.066f,y+.005f},{edge-.031f,.358f,.087f,y+.004f},
                    {edge,.371f,.126f,y}},
                    .021f,Machined,WheelGunmetal,finish);
        }
        break;
    case Model::Model3:
        // A nearly closed cover with swept scoops. The inset vane darkens the
        // trailing edge of each opening without covering the whole brake.
        for (int i=0;i<10;++i) {
            const float a=hand*Tau*i/10;
            blade<6>(g,a,hand,{
                {.062f,0,.306f,hub+.009f},{.098f,.035f,.299f,y+.007f},
                {.157f,.119f,.246f,y+.005f},{edge-.029f,.183f,.201f,y+.002f},
                {edge,.202f,.274f,y}},
                .014f,finish,WheelGunmetal,WheelShadow);
            blade(g,a,hand,{
                {.105f,-.210f,.070f,y-.008f},{.170f,-.129f,.075f,y-.006f},
                {edge,-.046f,.050f,y-.009f}},
                .012f,Barrel,WheelGunmetal,WheelShadow);
        }
        break;
    case Model::Vale:
        // Unequal satin ribbons sweep into a polished outer hoop.
        for (int i=0;i<5;++i) {
            const float a=hand*Tau*i/5;
            blade<4>(g,a,hand,{
                {.065f,0,.386f,hub-.004f},{.092f,.048f,.200f,hub+.004f},
                {.154f,.208f,.107f,y+.003f},{edge-.018f,.327f,.126f,y+.001f},
                {edge,.350f,.183f,y-.003f}},
                .021f,finish,Machined,WheelGunmetal);
            blade(g,a,hand,{
                {.079f,-.196f,.104f,hub-.002f},{.126f,-.237f,.075f,y-.003f},
                {.170f,-.166f,.048f,y+.002f},{edge,-.029f,.062f,y-.003f}},
                .019f,WheelGunmetal,Machined,Barrel);
        }
        annulus(g,edge-.010f,edge+.001f,y+.002f,.009f,Machined,WheelGunmetal,64);
        break;
    case Model::Alder:
        // Six short, deeply fluted castings under the tall all-weather tire.
        solid(6,.399f,.154f,.218f,0,steel(0xb9aa90,.32f),.007f);
        break;
    case Model::Headland:
        // Wide paired struts, joined by a short step at the rim.
        for (int i=0;i<6;++i) {
            const float a=i*Tau/6;
            for (float branch : {-1.f,1.f})
                blade<4>(g,a,branch,{
                    {.064f,.194f,.189f,hub-.004f},{.097f,.165f,.151f,hub+.005f},
                    {.153f,.139f,.099f,y+.003f},{edge-.034f,.185f,.087f,y+.004f},
                    {edge,.199f,.122f,y}},
                    .024f,finish,Machined,WheelGunmetal);
            blade<6>(g,a,1,{{edge-.029f,0,.168f,y-.010f},{edge,0,.236f,y-.003f}},
                     .017f,WheelGunmetal,Machined,Barrel);
        }
        break;
    case Model::Chiron:
        // The bright Y sits over a second, darker set of swept blades.
        splitSpokes(5,.123f,.285f,.062f,.081f,Machined);
        for (int i=0;i<5;++i)
            for (float sign : {-1.f,1.f})
                blade(g,hand*Tau*i/5,hand,{
                    {.083f,sign*.169f,.104f,hub-.008f},
                    {.154f,.024f+sign*.276f,.060f,lerp(hub,y,.40f)-.009f},
                    {edge,.062f+sign*.405f,.051f,y-.009f}},
                    .018f,WheelGunmetal,Machined,WheelShadow);
        break;
    case Model::Jesko:
        solid(5,.472f,.122f,.159f,-.116f,WheelGunmetal,.005f);
        break;
    case Model::Huayra:
        splitSpokes(7,.098f,.149f,.042f,.057f,steel(0xd3c1a4));
        break;
    case Model::LaFerrari:
        splitSpokes(5,.105f,.205f,0,.088f,Machined);
        break;
    case Model::Nevera:
        splitSpokes(5,.116f,.218f,.288f,.083f,Machined);
        break;
    case Model::Valkyrie:
        solid(7,.348f,.083f,.101f,.066f,WheelGunmetal,.004f);
        break;
    case Model::AMGOne: {
        solid(9,.268f,.072f,.081f,-.093f,Machined,0);
        // Thin carbon ring carried on the tips of the magnesium spokes.
        const float cap=width*.925f;
        annulus(g,edge-.039f,edge+.003f,cap,.008f,WheelShadow,Barrel,64);
        band(g,{edge-.039f,cap},{edge-.042f,cap-.004f},WheelGunmetal,64);
        for (int i=0;i<9;++i)
            band(g,{edge-.030f,cap+.0006f},{edge-.035f,cap+.0006f},
                 lacquer(0x28c1b0),5,hand*(Tau*i/9-.093f)-.168f,.336f);
        break;
    }
    case Model::McLarenF1:
        solid(5,.449f,.138f,.123f,0,Machined,0);
        band(g,{edge,y},{edge-.008f,y-.006f},Machined);
        break;
    case Model::Revuelto:
        splitSpokes(5,.137f,.336f,-.154f,.077f,steel(0xb4a790,.26f));
        break;
    case Model::FordGT:
        solid(10,.243f,.055f,.064f,.023f,steel(0x838992),0);
        break;
    case Model::GT3RS:
        solid(10,.244f,.062f,.084f,0,steel(0xe5c491),.003f);
        break;
    case Model::F40: {
        // Speedline split rim. The rear barrel runs much deeper than the front.
        const float seat=hub+.002f;
        const float star=edge-.030f;
        band(g,{edge+.001f,y},{star+.019f,seat},Machined);
        band(g,{star+.019f,seat},{star,seat},finish);
        band(g,{star,seat},{star,seat-.019f},Barrel);
        boltCircle(g,star+.009f,seat,20,.0035f,WheelGunmetal,Pi/20);
        for (int i=0;i<5;++i)
            blade(g,Tau*i/5,1,{
                {.062f,0,.476f,hub-.003f},{.086f,0,.318f,hub+.004f},
                {star-.021f,0,.116f,seat+.003f},{star+.002f,0,.105f,seat-.001f}},
                .024f,finish,Machined,WheelGunmetal);
        break;
    }
    case Model::GTR:
        solid(9,.262f,.062f,.096f,.053f,WheelGunmetal,.003f);
        break;
    case Model::LFA:
        solid(10,.206f,.049f,.070f,-.062f,Machined,0);
        break;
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

void bikeDisc(Geo g,const Spec& s,bool front) {
    const float y=front ? .055f : .069f;
    const float outer=s.brakeDiscRadius(front);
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

// Close both halves at the axle plane. Reflect the angular stations as
// well as the face so the two sides describe one swept casting.
void bikeSpokes(Geo face,float side,float rim,float width,bool front,Model model,Mat finish) {
    const float edge=rim-.015f;
    const float lip=front ? .026f : .40f*width;
    const Mat land=model==Model::Diavel || model==Model::H2R ? Machined : finish;
    const auto cast=[&](int count,float span,float sweep,float spread,Mat bevel) {
        for (int i=0;i<count;++i) {
            const float a=side*Tau*i/count;
            if (spread==0) {
                blade(face,a,side,{
                    {.036f,0,span*3.5f,.024f},{.073f,.19f*sweep,span*1.65f,.018f},
                    {.125f,.61f*sweep,span,.015f},{edge-.024f,.95f*sweep,span*.69f,lip*.76f},
                    {edge,sweep,span*1.13f,lip}},0,land,bevel,Barrel);
            } else {
                for (float sign : {-1.f,1.f}) {
                    const float tip=sweep+sign*spread;
                    blade(face,a,side,{
                        {.036f,sign*span*2.2f,span*2.2f,.022f},
                        {.076f,.21f*sweep+sign*span*1.4f,span*1.4f,.018f},
                        {.123f,.56f*sweep+sign*spread*.63f,span,.015f},
                        {edge-.026f,.94f*tip,span*.78f,lip*.74f},
                        {edge,tip,span*1.19f,lip}},0,finish,bevel,Barrel);
                }
            }
        }
    };
    // Number of roots, web half-span, sweep and fork opening per side.
    switch (model) {
    case Model::H2R:            cast(5,.140f,.073f,0,WheelGunmetal); break;
    case Model::Panigale:       cast(3,.088f,.175f,.395f,WheelGunmetal); break;
    case Model::M1000RR:        cast(7,.095f,-.163f,0,WheelGunmetal); break;
    case Model::R1M:            cast(10,.066f,.159f,0,WheelGunmetal); break;
    case Model::Fireblade:      cast(5,.124f,.229f,0,steel(0xe6bd85)); break;
    case Model::RSV4:           cast(5,.062f,.052f,.225f,steel(0xe25b40)); break;
    case Model::GSXR:           cast(6,.114f,-.216f,0,steel(0x4882db)); break;
    case Model::Hayabusa:       cast(7,.108f,.235f,0,Bronze); break;
    case Model::ZX14:           cast(10,.074f,.048f,0,WheelGunmetal); break;
    case Model::SuperDuke:      cast(5,.070f,-.211f,.248f,steel(0xffa369)); break;
    case Model::Streetfighter:  cast(3,.097f,-.137f,.448f,WheelGunmetal); break;
    case Model::SpeedTriple:    cast(5,.066f,.118f,.304f,WheelGunmetal); break;
    case Model::Brutale:        cast(5,.057f,.272f,.187f,Machined); break;
    case Model::Ego:            cast(6,.106f,.082f,0,WheelGunmetal); break;
    case Model::Lightning:      cast(10,.051f,-.037f,0,WheelGunmetal); break;
    case Model::H2SX:           cast(5,.072f,.173f,.191f,WheelGunmetal); break;
    case Model::Diavel:         cast(5,.153f,.352f,0,WheelGunmetal); break;
    case Model::Rocket:         cast(10,.077f,-.087f,0,WheelGunmetal); break;
    case Model::S1000XR:        cast(5,.078f,.017f,.294f,WheelGunmetal); break;
    case Model::SuperAdventure: cast(5,.084f,-.068f,.225f,WheelGunmetal); break;
    default: break;
    }
}

void spokedWheel(Geo middle,Geo g,float rim,bool front,const Spec& s,Mat finish) {
    const Model model=s.model;
    const bool touring=model==Model::GoldWing;
    const float half=front ? (touring ? .058f : .062f) : .079f;
    middle.tube({0,-half,0},{0,half,0},.041f,Barrel,32);
    for (float side : {-1.f,1.f}) {
        Geo face=wheelSide(g,side);
        if (front || side>0) bikeDisc(wheelSide(middle,side),s,front);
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
        if (s.seatHeight>0) {
            bikeSpokes(face,side,rim,s.bikeSection(front),front,model,finish);
            continue;
        }
        const Mat stripe=model==Model::Kite ? lacquer(0xd4322b) : steel(0xdfaa4e);
        band(face,{rim-.004f,front ? .057f : .085f},{rim-.008f,front ? .057f : .085f},stripe);
    }
    if (touring || s.seatHeight>0) return;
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

// Double the angular resolution across the crown, sharing the original
// 64 samples at both seats so the turned shell stays closed at the seams.
void ringLens(Geo g,V2 outer,V2 inner,float crest,float angle,Mat light) {
    constexpr int steps=128;
    std::array<V3,steps> radialSamples{};
    for (int i=0;i<steps;++i) radialSamples[i]=radial(angle+Tau*(float(i)/steps));
    constexpr float fillet=.0025f;
    const V2 profile[]{outer,{outer.x,crest-fillet},{outer.x-fillet,crest},
                       {inner.x+fillet,crest},{inner.x,crest-fillet},inner};
    const V2 normals[]{{1,0},{1,.35f},{.30f,1},{-.30f,1},{-1,.35f},{-1,0}};
    std::array<std::uint32_t,steps+1> prev{},row{};
    for (int j=0;j<6;++j) {
        const int stride=(j==0 || j==5) ? 2 : 1;
        const V2 p=profile[j],n=unit(normals[j]);
        for (int i=0;i<=steps;i+=stride) {
            const V3 out=radialSamples[i%steps];
            row[i]=g.vertex(out*p.x+V3{0,p.y,0},out*n.x+V3{0,n.y,0},
                            {float(i)/steps,float(j)/5},light);
        }
        if (j==1) {
            for (int i=0;i<steps;i+=2) {
                g.face(prev[i],row[i],row[i+1]);
                g.face(prev[i],row[i+1],prev[i+2]);
                g.face(prev[i+2],row[i+1],row[i+2]);
            }
        } else if (j==5) {
            for (int i=0;i<steps;i+=2) {
                g.face(prev[i],row[i],prev[i+1]);
                g.face(prev[i+1],row[i],row[i+2]);
                g.face(prev[i+1],row[i+2],prev[i+2]);
            }
        } else if (j) {
            for (int i=0;i<steps;++i) {
                g.face(prev[i],row[i],row[i+1]);
                g.face(prev[i],row[i+1],prev[i+1]);
            }
        }
        prev=row;
    }
}

void ringFace(Geo g,const Spec& s,V2 lip,float width,float side,bool front,Mat finish,
              Mat ribbon,Mat guide) {
    const bool bike=s.bike;
    const float radius=front ? s.frontRadius : s.rearRadius;
    const bool brake=bike && (side<0)==front;
    const float angle=side*treadSweep(bike);
    const float rotorEdge=s.brakeDiscRadius(front);
    const float bore=bike ? rotorEdge-.050f : radius*(s.model==Model::Parallax ? .575f : .55f);
    const float face=bike ? (front ? .030f : .041f) : lip.y-.009f;
    const float lightEdge=bike ? rotorEdge+.023f : lip.x-(s.model==Model::Meridian ? .023f : .027f);
    const Mat satin=steel(mixColor(Barrel.color,finish.color,.25f),.38f);
    V2 last=lip;
    const auto to=[&](float r,float y,Mat m) {
        band(g,last,{r,y},m,64,angle);
        last={r,y};
    };
    const auto lens=[&](float r,float y,float crest,Mat m) {
        ringLens(g,last,{r,y},crest,angle,m);
        last={r,y};
    };
    // Carry the light over both shoulders, clear of the sidewall silhouette.
    if (s.model==Model::Aster && front) to(lip.x-.007f,lip.y,finish);
    to(last.x-.0015f,lip.y-.001f,WheelShadow);
    const float crest=width+(bike ? .007f : .005f);
    lens(lightEdge,lip.y-(bike ? .010f : .002f),crest,ribbon);
    to(lightEdge,face,WheelShadow);
    to(lightEdge-.004f,face-.003f,finish);

    if (brake) {
        // Turn the ceramic disc and guide seat in one section. Keep the
        // 6 mm disc centered in the caliper with 33 mm of swept track.
        const float y=front ? .059f : .070f;
        to(bore+.008f,face-.003f,Barrel);
        to(bore+.008f,y-.006f,WheelGunmetal);
        to(rotorEdge,y-.006f,Barrel);
        to(rotorEdge,y-.001f,WheelGunmetal);
        to(rotorEdge-.002f,y,satin);
        to(bore+.017f,y,steel(0x77736e,.48f));
        to(bore+.013f,y-.001f,WheelShadow);
        lens(bore,y-.004f,y+.004f,guide);
    } else {
        // A continuous satin dish separates the two lenses at any wheel speed.
        to(bore+.024f,face-.006f,satin);
        const float seat=bike ? face : lip.y;
        to(bore+.020f,seat,finish);
        to(bore+(bike ? .014f : .017f),seat-.001f,WheelShadow);
        lens(bore,seat-.006f,bike ? face+.004f : width+.001f,guide);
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

void wheel(Geo g,const Spec& s,bool front,bool left,bool failed,Mesh* fixed,Mesh* spokes) {
    const float radius=front ? s.frontRadius : s.rearRadius;
    const float width=s.bike ? s.bikeSection(front) : .5f*(front ? s.tireWidths.x : s.tireWidths.y);
    const float hand=left ? -1.f : 1.f;
    float rim=.216f,stem=.51f;
    Mat finish=WheelGunmetal,chamfer=Machined;
    // Nominal diameter is measured at the bead seat, below the outer flange.
    const auto flange=[](float inches) { return inches*.0127f+.010f; };
    const auto car=[&](int frontInches,int rearInches,Mat metal) {
        rim=flange(front ? frontInches : rearInches);
        finish=metal;
    };
    const auto bike=[&](Mat metal,Mat lip,float inches=17.f) {
        rim=flange(inches);
        finish=metal;
        chamfer=lip;
    };
    Mat ribbon,guide;
    switch (s.model) {
    case Model::Kestrel:
        rim=front ? .251f : .265f;
        finish=steel(0x89919b,.27f);
        break;
    case Model::Alba:
        rim=.273f;
        finish=steel(0xc5c4be,.30f);
        break;
    case Model::Vesper:
        rim=front ? .264f : .278f;
        finish=Bronze;
        break;
    case Model::Halcyon:
        rim=.279f;
        finish=steel(0x544d65,.24f);
        ribbon=lit(0xff6357,3.5f); guide=lit(0xff9983,2.4f);
        break;
    case Model::Kite: break;
    case Model::Wraith:
        rim=front ? .238f : .247f;
        finish=steel(0xb6a389,.29f);
        ribbon=lit(0x12dfff,3.8f); guide=lit(0x60f3ff,2.1f);
        break;
    case Model::P1:
        rim=flange(front ? 19 : 20);
        finish=steel(0x45505b,.23f);
        chamfer=WheelGunmetal;
        stem=0;
        break;
    case Model::MissionS:
        rim=flange(front ? 20 : 21);
        finish=steel(0xe4e5e3,.26f);
        stem=Pi/5;
        break;
    case Model::SVJ:
        rim=flange(front ? 20 : 21);
        finish=steel(0xab8966,.31f);
        break;
    case Model::Gannet:
        rim=flange(front ? 20 : 21);
        finish=steel(0x484b54,.24f);
        break;
    case Model::Monarch:
        rim=flange(front ? 21 : 22);
        finish=steel(0x978578,.25f);
        break;
    case Model::Relay:
        rim=flange(front ? 21 : 22);
        finish=steel(0xb3cbda,.23f);
        ribbon=lit(0xd6f7ff,2.8f); guide=lit(0x18dfff,3.2f);
        break;
    case Model::Peregrine:
        rim=flange(front ? 19 : 20);
        finish=steel(0x877970,.27f);
        break;
    case Model::Caldera:
        rim=flange(front ? 20 : 21);
        finish=steel(0x656970,.26f);
        break;
    case Model::Meridian:
        rim=flange(front ? 21 : 22);
        finish=steel(0xd8b27b,.24f);
        ribbon=lit(0xffdc95,2.7f); guide=lit(0xffb763,1.9f);
        break;
    case Model::Tern:
        rim=flange(front ? 19 : 20);
        finish=steel(0x45565c,.23f);
        break;
    case Model::Parallax:
        rim=flange(front ? 21 : 22);
        finish=steel(0x645580,.23f);
        ribbon=lit(0x9a40ff,4.3f); guide=lit(0xc9aaff,2.6f);
        break;
    case Model::Marlin:
        rim=flange(front ? 19 : 20);
        finish=steel(0xcc8050,.24f);
        ribbon=lit(0x2778ff,4.2f); guide=lit(0xffac38,3.2f);
        break;
    case Model::Aster:
        rim=flange(19);
        finish=steel(0xe3e0ce,.23f);
        ribbon=lit(0x3defa1,3.1f); guide=lit(0xc1ffe0,2.2f);
        break;
    case Model::Brontide:
        rim=flange(17);
        finish=steel(0x514c48,.27f);
        break;
    case Model::Stingray:
        rim=flange(front ? 19 : 20);
        finish=steel(0x363b43,.27f);
        break;
    case Model::GoldWing:
        rim=flange(front ? 18 : 16);
        finish=steel(0x9fa6ac,.24f);
        break;
    case Model::Chiron:    car(20,21,steel(0x919ba4,.23f)); break;
    case Model::Jesko:     car(20,21,steel(0x292d34,.26f)); break;
    case Model::Huayra:    car(20,21,steel(0x6b645c,.27f)); break;
    case Model::LaFerrari: car(19,20,steel(0x96989b,.26f)); break;
    case Model::Nevera:    car(20,20,steel(0x444b57,.26f)); break;
    case Model::Valkyrie:  car(20,21,steel(0x303439,.34f)); break;
    case Model::AMGOne:    car(19,20,steel(0x464b51,.26f)); break;
    case Model::McLarenF1: car(17,17,steel(0xb8b9b5,.29f)); break;
    case Model::Revuelto:  car(20,21,steel(0x484746,.25f)); break;
    case Model::FordGT:    car(20,20,steel(0x515861,.26f)); break;
    case Model::GT3RS:     car(20,21,steel(0xb19263,.32f)); break;
    case Model::F40:       car(17,17,steel(0xd3d3cf,.25f)); break;
    case Model::GTR:
        car(20,20,steel(0x343539,.29f));
        chamfer=lacquer(0xd92d32);
        break;
    case Model::LFA:       car(20,20,steel(0x909298,.25f)); break;
    case Model::H2R:            bike(Barrel,lacquer(0x77bb38)); break;
    case Model::Panigale:       bike(steel(0x34353a,.26f),lacquer(0xd42b2d)); break;
    case Model::M1000RR:        bike(steel(0x282b30,.37f),WheelGunmetal); break;
    case Model::R1M:
    case Model::Lightning:      bike(lacquer(0x202126),WheelGunmetal); break;
    case Model::Fireblade:      bike(steel(0xb88b51,.30f),steel(0xe0ba81)); break;
    case Model::RSV4:           bike(lacquer(0xcd3028),steel(0xe46344)); break;
    case Model::GSXR:           bike(lacquer(0x1554ab),lacquer(0x84ccff)); break;
    case Model::Hayabusa:       bike(steel(0x584838,.32f),Bronze); break;
    case Model::ZX14:           bike(steel(0x393e43,.28f),Machined); break;
    case Model::SuperDuke:      bike(lacquer(0xf36319),steel(0xff9542)); break;
    case Model::Streetfighter:  bike(steel(0x393739,.28f),WheelGunmetal); break;
    case Model::SpeedTriple:    bike(steel(0x353638,.28f),Machined); break;
    case Model::Brutale:        bike(steel(0x454345,.27f),lacquer(0xc52725)); break;
    case Model::Ego:            bike(steel(0x474b51,.29f),lacquer(0xb9cd3e)); break;
    case Model::H2SX:           bike(steel(0x31383c,.31f),lacquer(0x539446)); break;
    case Model::Diavel:         bike(Barrel,Machined); break;
    case Model::Rocket:         bike(steel(0x26282a,.32f),WheelGunmetal,front ? 17 : 16); break;
    case Model::S1000XR:        bike(steel(0x474c55,.28f),WheelGunmetal); break;
    case Model::SuperAdventure: bike(steel(0x303337,.32f),lacquer(0xf47026),front ? 19 : 17); break;
    case Model::Civic:    car(18,18,steel(0x22252b,.18f)); chamfer=WheelGunmetal; break;
    case Model::RAV4:     car(19,19,steel(0x363a41,.31f)); stem=Pi/5; break;
    case Model::Model3:   car(18,18,steel(0x434950,.36f)); chamfer=WheelGunmetal; stem=hand*.51f; break;
    case Model::Vale:     car(18,18,steel(0xa5acb4,.27f)); stem=hand*.81f; break;
    case Model::Alder:    car(17,17,steel(0x80715e,.37f)); chamfer=WheelGunmetal; break;
    case Model::Headland: car(20,20,steel(0x9ca1a4,.30f)); break;
    }
    const bool open=ribbon.glow>0;
    for (float side : {-1.f,1.f}) {
        Geo face=wheelSide(g,side);
        if (failed) {
            const int phase=(front ? 4 : 0)+(left ? 2 : 0)+(side>0 ? 1 : 0);
            shreddedTire(face,failedRadius(s,front),width,rim,side,s.bike,phase);
        } else tire(face,radius,width,rim,side,s,s.bike || side==hand);
        Geo rimFace{open && fixed ? *fixed : g.mesh,face.frame};
        const V2 lip=rimLip(rimFace,rim,width,side,s,finish,chamfer,failed,open);
        if (open) ringFace(rimFace,s,lip,width,side,front,finish,ribbon,guide);
    }
    if (open) return;
    const Geo web{spokes ? *spokes : g.mesh,g.frame};
    const Geo face=wheelSide(web,s.bike ? 1.f : hand);
    valve(face,rim,width,stem);
    if (!s.bike) carFace(wheelSide(g,hand),face,s,rim,width,hand,front,finish);
    else spokedWheel(g,web,rim,front,s,finish);
}

Smear smeared(const Mesh& spokes) {
    constexpr int rings=16,around=180,sides=64;
    struct Seen {
        float y=-1e9f,metal=0,rough=0;
        V3 color{};
    };
    Smear out;
    float inner=1e9f,outer=0;
    for (const Vertex& v:spokes.vertices) {
        const float r=std::hypot(v.p.x,v.p.z);
        inner=std::min(inner,r);
        outer=std::max(outer,r);
    }
    if (outer<=inner) return out;
    const float step=(outer-inner)/rings;
    float filled=0,area=0;
    for (float side:{-1.f,1.f}) {
        // Look along the axle and keep what is nearest in every direction from the hub.
        std::vector<Seen> seen(rings*around);
        for (std::size_t t=0;t<spokes.indices.size();t+=3) {
            const Vertex &a=spokes.vertices[spokes.indices[t]],&b=spokes.vertices[spokes.indices[t+1]],&c=spokes.vertices[spokes.indices[t+2]];
            const float facing=side*unit(a.n+b.n+c.n).y;
            if (facing<=.02f) continue;
            const Mat& m=a.mat;
            const V3 color=V3{float(m.color>>16),float((m.color>>8)&255),float(m.color&255)}*(.35f+.65f*facing);
            const int n=clamp(int(std::max({len(b.p-a.p),len(c.p-b.p),len(a.p-c.p)})/.003f)+1,1,80);
            for (int i=0;i<=n;++i) for (int j=0;i+j<=n;++j) {
                const V3 p=a.p+(b.p-a.p)*(float(i)/n)+(c.p-a.p)*(float(j)/n);
                const int ring=clamp(int((std::hypot(p.x,p.z)-inner)/step),0,rings-1);
                const int way=int((std::atan2(p.z,p.x)/Tau+1)*around)%around;
                Seen& cell=seen[std::size_t(ring*around+way)];
                if (side*p.y>cell.y) cell={side*p.y,m.metal,m.rough,color};
            }
        }
        struct Row {float y=0,cover=0; Mat mat;};
        std::array<Row,rings> rows;
        for (int ring=0;ring<rings;++ring) {
            Seen sum{.y=0};
            float count=0;
            for (int way=0;way<around;++way) if (const Seen& cell=seen[std::size_t(ring*around+way)]; cell.y>-1) {
                sum.y+=cell.y; sum.metal+=cell.metal; sum.rough+=cell.rough; sum.color+=cell.color;
                ++count;
            }
            if (!count) continue;
            const V3 mean=sum.color/count;
            rows[std::size_t(ring)]={sum.y/count,count/around,
                Mat{RGB(mean.x)<<16 | RGB(mean.y)<<8 | RGB(mean.z),std::max(.34f,sum.rough/count),sum.metal/count}};
            const float r=inner+(float(ring)+.5f)*step;
            filled+=r*count/around;
            area+=r;
        }
        if (!area) continue;
        const float whole=filled/area;
        Geo face=wheelSide({out.mesh},side);
        std::uint32_t last=0;
        bool joined=false;
        for (int ring=rings-1;ring>=0;--ring) {
            const Row& row=rows[std::size_t(ring)];
            if (!row.cover) {joined=false; continue;}
            const Row& next=rows[std::size_t(std::max(0,ring-1))];
            const V2 n=next.cover && ring ? unit(V2{next.y-row.y,step}) : V2{0,1};
            const float r=inner+(ring==rings-1 ? float(rings) : ring ? float(ring)+.5f : 0.f)*step;
            const float level=std::min(1.15f,std::sqrt(row.cover/whole));
            const auto first=std::uint32_t(out.mesh.vertices.size());
            for (int i=0;i<=sides;++i) {
                const float turn=Tau*float(i%sides)/sides;
                // One long smear and a shorter one opposite show which way it turns, and never seem to stand still like the spokes.
                const float glint=.72f+.62f*std::pow(.5f+.5f*std::cos(turn),3.f)+.22f*std::pow(.5f+.5f*std::cos(turn-2.6f),6.f);
                Mat m=row.mat;
                const auto tone=[&](int shift) {return RGB(clamp(float((row.mat.color>>shift)&255)*level*glint,0.f,255.f))<<shift;};
                m.color=tone(16)|tone(8)|tone(0);
                const V3 ray{std::cos(turn),0,std::sin(turn)};
                face.vertex(ray*r+V3{0,row.y+.002f,0},ray*n.x+V3{0,n.y,0},{float(i)/sides,r},m);
            }
            if (joined) for (std::uint32_t i=0;i<sides;++i) {
                face.face(last+i,first+i,first+i+1);
                face.face(last+i,first+i+1,last+i+1);
            }
            last=first;
            joined=true;
        }
    }
    out.cover=area ? clamp(1.15f*filled/area,.22f,.86f) : 0.f;
    return out;
}

} // namespace night

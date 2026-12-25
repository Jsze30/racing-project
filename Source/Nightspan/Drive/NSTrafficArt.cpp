#include "NSCoachwork.h"
#include <numbers>

namespace night {
namespace {
constexpr int Compact=0, Van=1, Taxi=2, Sedan=3;
constexpr Mat Trim{0x161d24,.41f,.22f};
constexpr Mat Undertray=rubber(0x0a0d11);

// Half extents and longitudinal stations shared by all four silhouettes and the lamp pass.
struct TrafficProfile {
    float length,width,axle,radius;
    float belt,roof,back,front,roofBack,roofFront;
    float lampWidth,lampHeight,tailWidth,tailHeight,rake;

    float lampCenter(bool rear) const {return rear ? .677f : .624f;}
    float halfTrack() const {return width-.129f;}
    float shoulder() const {return width-.124f;}
    V3 socket(bool rear) const {
        return {(rear ? -1.f : 1.f)*(length+.011f),width-.24f-.5f*(rear ? tailWidth : lampWidth),
                lampCenter(rear)+rake*.5f};
    }
    float wheelOpening() const {return radius+.051f;}
    float wheelLip() const {return wheelOpening()+.034f;}
    float deckHeight(float x) const {
        return belt-.058f*sat((x-front)/(length-.16f-front));
    }
};

constexpr TrafficProfile profiles[]{
    {2.05f,.90f,1.30f,.315f, .91f,1.50f,-1.82f,1.16f,-1.32f,.39f, .34f,.067f,.30f,.078f,.087f},
    {2.40f,.95f,1.51f,.350f,1.02f,2.06f,-2.21f,1.77f,-2.14f,1.10f,.29f,.130f,.115f,.30f,0},
    {2.05f,.90f,1.32f,.325f, .94f,1.62f,-1.78f,1.28f,-1.48f,.65f, .25f,.120f,.20f,.165f,.012f},
    {2.05f,.90f,1.24f,.310f, .86f,1.41f,-1.48f, .99f, -.80f,.22f, .31f,.088f,.39f,.071f,.026f}
};

float doorSplit(int style) {return style==Van ? .335f : -.135f;}

V3 opposite(V3 p) {return {p.x,-p.y,p.z};}

// Follow the outline up the tail, over the roof and down the nose.
void across(Geo g,V3 a,V3 b,Mat m) {
    g.quad(opposite(a),opposite(b),b,a,m);
}

void flank(Geo g,float side,V3 a,V3 b,V3 c,V3 d,Mat m) {
    if (side>0) g.quad(a,b,c,d,m);
    else g.quad(opposite(d),opposite(c),opposite(b),opposite(a),m);
}

// A single outboard face per style. Mirror the mount on the left before rolling
// around the steered axle so the crown of every tire moves forward together.
Mesh roadWheel(const TrafficProfile& p,int style,bool near,bool failed=false) {
    Mesh mesh;
    Geo g{mesh};
    const int n=failed ? 32 : near ? 16 : 10; // Parked cars wear the far wheel even beside the road.
    const V3 out{0,1,0};
    const float r=p.radius;
    auto ring=[&](int sides,float radius,float offset,Mat mat,float tilt=0.f,float sweep=0.f) {
        auto start=std::uint32_t(mesh.vertices.size());
        for (int i=0;i<sides;++i) {
            V2 d=dir(Tau*i/sides-Pi*.5f+sweep);
            V3 radial{d.x,0,d.y};
            g.vertex(radial*(radius*r)+offset*out,lerp(out,radial,tilt),d,mat);
        }
        return start;
    };
    auto band=[&](unsigned a,unsigned b,int sides) {
        for (int i=0;i<sides;++i) {
            int j=(i+1)%sides;
            g.face(a+i,b+j,a+j);
            g.face(a+i,b+i,b+j);
        }
    };
    auto cap=[&](unsigned a,int sides,bool inner=false) {
        for (int i=2;i<sides;++i) {
            if (inner) g.face(a,a+i-1,a+i);
            else g.face(a,a+i,a+i-1);
        }
    };
    const float belt=failed ? failedRadius(TrafficCar{.style=style}.chassis(),true)/r : 1.f;
    const auto inside=ring(n,belt,-.096f,rubber(),1.16f);
    const auto tread=ring(n,belt,failed ? .029f : near ? .075f : .096f,rubber(),near ? 1.f : .83f);
    band(inside,tread,n);
    cap(inside,n,true);
    const float rim=style==Van ? .58f : style==Sedan ? .73f : .665f;
    if (!near) {
        cap(tread,n);
        const RGB finish=style==Compact ? 0xb6c9d1 : style==Van ? 0x887b70 :
                         style==Taxi ? 0xb49c71 : 0x85909c;
        cap(ring(n,rim,.099f,steel(finish),.11f),n);
        return mesh;
    }
    if (failed) {
        // The narrow belt supports the car. Torn flaps reveal the barrel and
        // a strip of fabric, with every tip inside the rolling radius.
        // A triangle belongs to a single material section. Duplicate the
        // two seam rings so rubber and metal meet without sharing vertices.
        constexpr float innerEdge=.036f,outerEdge=.078f;
        const auto barrel=ring(n,rim,innerEdge,steel(0x50535a,.56f),1.f);
        const auto bead=ring(n,rim,outerEdge,steel(0x50535a,.56f),1.f);
        band(tread,ring(n,rim,innerEdge,rubber(0x262429),.1f),n);
        band(barrel,bead,n);
        auto torn=[&](float y,Mat mat,float tilt) {
            auto start=std::uint32_t(mesh.vertices.size());
            Rng rng{unsigned(style)};
            for (int i=0;i<n;++i) {
                V2 d=dir(Tau*i/n-Pi*.5f);
                V3 radial{d.x,0,d.y};
                float flap=rng.range(.08f,.95f);
                g.vertex(radial*(lerp(rim,belt,flap)*r)+out*(y+.014f*flap),
                         lerp(out,radial,tilt),d,mat);
            }
            return start;
        };
        const auto cord=torn(.080f,rubber(0x827764),1.f);
        const auto edge=torn(.088f,rubber(0x262429),.44f);
        band(ring(n,rim,outerEdge,rubber(0x827764),.15f),cord,n);
        band(cord,edge,n);
        const auto cheek=ring(n,rim,.096f,rubber(0x14181d),.08f);
        band(edge,cheek,n);
        cap(cheek,n);
    } else {
        const auto cheek=ring(n,.904f,.096f,rubber(0x1b2026),.16f);
        band(tread,cheek,n);
        cap(cheek,n);
    }
    const Mat machined=steel(0xd4dce1,.24f), graphite=steel(0x303b47,.35f);
    // The exposed rim keeps the same indexing even when the torn tire doubles its samples.
    const float throat=rim-(style==Taxi ? .15f : style==Van ? .10f : .055f);
    const Mat flange=style==Van ? steel(0x919da3,.44f) : style==Taxi ? steel(0xe7b15b,.30f) : machined;
    const auto lip=ring(16,rim,.099f,flange,.36f);
    const auto inner=ring(16,throat,.104f,flange,style==Taxi ? -.21f : .04f);
    band(lip,inner,16);

    if (style==Compact || style==Taxi) {
        // A narrow cooling slot isolates the pod's lenticular shield.
        // On the cab the broad outer ring carries the bright finish instead.
        const Mat shield=style==Taxi ? graphite : Mat{0xc5dbe2,.26f,.38f};
        const auto edge=ring(16,throat-.072f,.100f,shield,.28f);
        const auto center=g.vertex(out*.108f,out,{},shield);
        for (int i=0;i<16;++i) g.face(edge+i,center,edge+(i+1)%16);
        cap(ring(8,style==Taxi ? .17f : .14f,.109f,style==Taxi ? machined : graphite,.20f),8);
        cap(ring(4,.078f,.113f,style==Taxi ? graphite : steel(0x68c7dc),0,Pi*.25f),4);
        // Two opposed indexing marks register rotation on an otherwise smooth disc.
        for (int i:{0,8}) {
            auto mark=[&](int j,float t) {
                return lerp(mesh.vertices[edge+i+j].p,out*.108f,t)+out*.002f;
            };
            g.quad(mark(0,.06f),mark(0,.14f),mark(1,.14f),mark(1,.06f),style==Taxi ? flange : graphite);
        }
    } else if (style==Van) {
        // Four broad cast dogs leave square vents around the copper drive cover.
        const auto drive=ring(8,.354f,.108f,flange,.28f);
        for (int i=0;i<8;i+=2) {
            const auto k=inner+i*2;
            g.face(k,drive+i,k+1);
            g.face(k+1,drive+i,drive+i+1);
            g.face(k+1,drive+i+1,k+2);
        }
        cap(ring(8,.354f,.108f,graphite),8);
        cap(ring(8,.268f,.111f,steel(0xd68c56,.38f),.26f),8);
        cap(ring(6,.119f,.113f,graphite),6);
    } else {
        // Fold the trailing edge into the intake, leaving half of each slot open.
        const auto vane=ring(8,.273f,.108f,machined,.22f,.60f);
        for (int i=0;i<8;++i) {
            const auto k=inner+i*2, next=vane+(i+1)%8;
            g.face(k,vane+i,k+1);
            g.face(k+1,vane+i,next);
            const auto a=mesh.vertices[k+1].p,b=mesh.vertices[inner+(i*2+2)%16].p;
            g.tri(a,mesh.vertices[next].p,lerp(a,b,.48f),steel(0x697889,.28f));
        }
        cap(ring(8,.273f,.108f,graphite,0,.60f),8);
        cap(ring(6,.132f,.113f,machined,.26f),6);
    }
    return mesh;
}

// The inner front tire sweeps beneath the floor at full steering lock.
constexpr float WellDepth=.46f;

void fender(Geo g,float side,float x,const TrafficProfile& p,Mat paint,int style) {
    constexpr int steps=8;
    const Mat arch=style==Sedan ? steel(0x394551,.24f) : Trim;
    const float square=style==Van ? .39f : style==Compact ? .29f : style==Taxi ? .19f : .10f;
    const float r=p.wheelOpening();
    const auto start=std::uint32_t(g.mesh.vertices.size());
    auto face=[&](unsigned a,unsigned b,unsigned c) {
        if (side>0) g.face(a,b,c);
        else g.face(a,c,b);
    };
    auto prev=start;
    // One cross-section through the liner, rolled lip and painted fender.
    for (int i=0;i<=steps+2;++i) {
        V2 v=i<=1 ? V2{-1,0} : i>=steps+1 ? V2{1,0} : dir(Pi*(1-float(i-1)/steps));
        V3 radial{v.x,0,v.y}, outward{0,side,0};
        V3 edge=V3{x,side*p.width,p.radius}+radial*r;
        if (!i || i==steps+2) edge.z=.18f;
        V3 inside=edge-outward*WellDepth;
        // Keep the swept tire envelope round. Push the haunches out
        // above it, fading the crown into the flat shut faces at each end.
        V3 outer{x+p.wheelLip()*v.x*(1+square*.65f*v.y*v.y),
                 side*(p.width-.022f+.014f*v.y),
                 edge.z+v.y*(p.wheelLip()*(1+square*v.x*v.x)-r+.019f)};
        auto k=g.vertex(inside,outward,{},Undertray);
        g.vertex(inside,-radial,{},Undertray);
        g.vertex(edge,-radial,{},Undertray);
        g.vertex(edge,outward+.12f*radial,{},arch);
        g.vertex(outer,outward+.68f*radial,{},arch);
        if (i && i<=steps+1) {
            g.vertex(outer,outward+.06f*radial,{},paint);
            g.vertex({outer.x,side*(p.width-.022f),p.belt-.072f},{.07f*outer.x,side,.17f},{},paint);
        }
        if (!i) continue;
        if (i>1) face(start,prev,k);
        for (int j:{1,3,5}) {
            if (j==5 && (i==1 || i==steps+2)) continue;
            const auto a=prev+j,b=k+j;
            face(a,a+1,b+1);
            face(a,b+1,b);
        }
        prev=k;
    }
}

void runningGear(Geo g,const TrafficProfile& p,int style,int detail,Mat paint) {
    const float cut=p.length-.16f, y=p.width-.022f;
    const float top=p.belt-.072f;
    const float opening=p.wheelLip();
    const Mesh wheel=detail ? roadWheel(p,style,false) : Mesh{};
    const float end=p.axle-opening;
    const float sill=style==Van ? .355f : style==Taxi ? .324f : style==Compact ? .305f : .273f;
    const float lift=style==Compact ? .147f : style==Sedan ? .119f : .042f;
    for (float side:{-1.f,1.f}) {
        if (!detail) {
            // The battery rail catches the sky below a recessed door skin.
            // Its upper edge rises toward the rear arch.
            const Mat rail=steel(style==Van ? 0xba7651 : style==Taxi ? 0xb4bfc4 : 0x687b89,.29f);
            const float split=doorSplit(style);
            auto panel=[&](float x,float z,float inset) {
                return std::array<V3,6>{{
                    {x,y,.18f},
                    {x,y+.013f*inset,z-.027f},
                    {x,y-.021f*inset,z},
                    {x,y-.064f*inset,z+.044f},
                    {x,y,style==Taxi ? .52f : top-.203f},
                    {x,y,top}
                }};
            };
            auto a=panel(-end,sill+lift,0);
            auto mid=panel(split,sill,1);
            auto b=panel(end,sill+.024f,0);
            for (int i=0;i<3;++i) {
                Mat finish=i==0 ? Trim : i==1 ? rail : Undertray;
                flank(g,side,a[i],a[i+1],mid[i+1],mid[i],finish);
                flank(g,side,mid[i],mid[i+1],b[i+1],b[i],finish);
            }
            // End the door gap at the single crease above the fixed rail.
            const V3 gap{.005f,0,0};
            for (int i:{3,4}) {
                V3 offset=i==3 ? V3{} : gap;
                flank(g,side,a[i],a[i+1],mid[i+1]-gap,mid[i]-offset,paint);
                flank(g,side,mid[i]+offset,mid[i+1]+gap,b[i+1],b[i],paint);
            }
            flank(g,side,mid[4]-gap,mid[5]-gap,mid[5]+gap,mid[4]+gap,Trim);
            if (side>0) g.tri(mid[3],mid[4]-gap,mid[4]+gap,Trim);
            else g.tri(opposite(mid[3]),opposite(mid[4]+gap),opposite(mid[4]-gap),Trim);
        } else {
            V3 rear{-cut,y,sill+.55f*lift},front{cut,y,sill};
            flank(g,side,{-cut,y,.18f},rear,front,{cut,y,.18f},Trim);
            flank(g,side,rear,{-cut,y,top},{cut,y,top},front,paint);
        }
        for (float x:{-p.axle,p.axle}) {
            if (!detail) fender(g,side,x,p,paint,style);
            else g.mesh.append(wheel,g.local({x,side*(p.width-.096f),p.radius},side>0 ? 0 : Pi).frame);
        }
        if (detail) {
            flank(g,side,{-cut,y,top},{-cut,p.width-.09f,p.belt},
                  {cut,p.width-.09f,p.belt},{cut,y,top},paint);
            continue;
        }
        // Change the paint normal continuously through the shoulder and
        // turn the highlight down at the ends, away from the window sill.
        for (float x:{-cut,-p.axle,0.f,p.front,cut}) {
            float flare=1-std::abs(x)/cut;
            V3 n{.07f*x,side,.17f};
            const auto k=g.vertex({x,side*y,top},n,{},paint);
            g.vertex({x,side*(y-.034f+flare*.025f),(top+p.deckHeight(x))*.5f+flare*.016f},{0,side,.96f}, {},paint);
            g.vertex({x,side*(p.width-.09f),p.deckHeight(x)},{0,.22f*side,1}, {},paint);
            if (x==-cut) continue;
            for (int i=0;i<2;++i) {
                auto a=k-3+i,b=k+i;
                if (side<0) std::swap(a,b);
                g.face(a,a+1,b+1);
                g.face(a,b+1,b);
            }
        }
    }
    if (detail) {
        across(g,{cut,y,.18f},{-cut,y,.18f},Undertray);
        return;
    }
    for (float sign:{-1.f,1.f}) {
        Geo cap=g.local(V3{},sign>0 ? 0 : Pi);
        const float inner=p.axle+opening;
        V3 foot{cut,y,.18f}, tip{inner,y,sill};
        for (float side:{-1.f,1.f}) flank(cap,side,tip,{inner,y,top},{cut,y,top},foot,paint);
        cap.tri({inner,y,.18f},tip,foot,Trim);
        cap.tri(opposite(foot),opposite(tip),{inner,-y,.18f},Trim);
        across(cap,foot,{inner,y,.18f},Undertray);
        across(cap,{inner,p.width-WellDepth,.18f},{end,p.width-WellDepth,.18f},Undertray);
        across(cap,{end,y,.18f},{end-.08f,y-.18f,.085f},Undertray);
        flank(g,sign,{-end,y,.18f},{end,y,.18f},{end-.08f,y-.18f,.085f},{-end+.08f,y-.18f,.085f},Undertray);
    }
    across(g,{end-.08f,y-.18f,.085f},{-end+.08f,y-.18f,.085f},Undertray);
}

// Recess the radiator behind the bumper. Leave a return on the lower
// edge to catch overhead light even with the front of the car in shade.
void intake(Geo g,V3 lip,V3 chin,Mat paint,int style) {
    // The plate sits on a solid bridge between two cooling ducts. Sweep
    // the taxi inlets out to the sill and tuck the pod's inside its vents.
    const bool van=style==Van;
    V3 top{lip.x,.54f,.526f}, base{chin.x,.478f,.367f};
    V3 neck{lip.x,.267f,top.z}, root{chin.x,.348f,base.z};
    if (van) {
        top.y=.703f; base.y=.687f;
        neck.y=.278f; root.y=.278f;
    } else if (style==Taxi) {
        top.y=.526f; base.y=.709f;
        neck.y=.362f; root.y=.266f;
    } else if (style==Sedan) {
        top.y=.728f; base.y=.60f;
        neck.y=.252f; root.y=.407f;
    }

    // Join the bridge to both painted rails at the duct corners, so dents
    // pull the opening and surrounding metal through the same points.
    auto corners=[&](V3 v) {
        const auto right=g.vertex(v,{1,0,0},{},paint);
        g.vertex(opposite(v),{1,0,0},{},paint);
        return right;
    };
    auto pair=[&](unsigned i,unsigned j,unsigned k) {
        g.face(i,j,k);
        g.face(i+1,k+1,j+1);
    };
    auto rail=[&](unsigned upper,unsigned lower) {
        g.face(upper,upper+1,lower+1);
        g.face(upper,lower+1,lower);
    };
    const auto brow=corners(lip), toe=corners(chin);
    const auto high=corners(top), low=corners(base);
    const auto above=corners(neck), below=corners(root);
    rail(brow,above);
    rail(below,toe);
    pair(brow,above,high);
    pair(toe,low,below);
    pair(toe,brow,high);
    pair(toe,high,low);
    if (van || style==Compact) across(g,neck,root,Trim);
    else rail(above,below);

    // Inset along the sloping walls so both returns face the road even
    // where the opening flares sharply toward the wheels.
    const float depth=van ? .064f : .047f;
    const V3 inset{-depth,.024f,0};
    const V3 a=lerp(neck,root,.09f)+inset, b=lerp(top,base,.09f)+opposite(inset);
    const V3 c=lerp(top,base,.82f)+opposite(inset), d=lerp(neck,root,.82f)+inset;
    const Mat edge=steel(van ? 0xc58255 : style==Taxi ? 0xd6c69b : 0x8198a8,.31f);
    for (float side:{-1.f,1.f}) {
        flank(g,side,neck,a,b,top,Trim);
        flank(g,side,top,b,c,base,Trim);
        flank(g,side,base,c,d,root,edge);
        flank(g,side,root,d,a,neck,Trim);
        flank(g,side,a,d,c,b,Undertray);
        if (van) {
            // Copper heat exchanger blades span the square cold-chain intakes.
            auto blade=[&](float height,float recess,float wall) {
                const V3 offset{-recess*depth,wall*recess*.024f,0};
                return (wall>0 ? lerp(neck,root,height) : lerp(top,base,height))+offset;
            };
            flank(g,side,blade(.40f,.54f,1),blade(.57f,.75f,1),
                  blade(.57f,.75f,-1),blade(.40f,.54f,-1),edge);
        }
    }
}

void bumper(Geo g,int style,Mat paint,bool rear,bool near) {
    const auto& p=profiles[style];
    const float cut=p.length-.16f, y=p.width-.022f;
    const float z=p.belt-.072f;
    const V3 foot{p.length-.061f,p.width-.18f,.215f};
    const V3 chin{p.length,p.shoulder(),.34f};
    const V3 lip{p.length,chin.y,rear ? z : std::max(.77f,z-.105f)};
    const V3 crown{cut,p.width-.09f,near && !rear ? p.deckHeight(cut) : p.belt};
    for (float side:{-1.f,1.f}) {
        V3 sill{cut,y,.18f}, shoulder{cut,y,z};
        flank(g,side,sill,shoulder,lip,chin,paint);
        if (side>0) {
            g.tri(sill,chin,foot,Trim);
            g.tri(shoulder,crown,lip,paint);
        } else {
            g.tri(opposite(sill),opposite(foot),opposite(chin),Trim);
            g.tri(opposite(shoulder),opposite(lip),opposite(crown),paint);
        }
    }
    across(g,crown,lip,paint);
    if (near && !rear) intake(g,lip,chin,paint,style);
    else across(g,lip,chin,paint);
    if (near) {
        // Turn the tray back out into a short skid lip. Leave the sedan's
        // outer ports on their original plane and the van a broad load step.
        const bool ports=rear && style==Sedan;
        const float span=style==Van ? .691f : style==Taxi ? .554f : .399f;
        const V3 fold{p.length-(ports ? .048f : .075f),span,.244f};
        across(g,chin,fold,Undertray);
        across(g,fold,foot,steel(style==Van ? 0x747f82 : 0x50616e,.42f));
        g.tri(chin,fold,foot,Trim);
        g.tri(opposite(chin),opposite(foot),opposite(fold),Trim);
    } else across(g,chin,foot,Trim);
    // Wrap a side marker around the chamfer, following the bumper taper.
    for (float side:{-1.f,1.f}) {
        float h=p.lampCenter(rear)+p.rake;
        auto marker=[&](float t,float height) {
            return V3{lerp(cut,chin.x,t)+.003f,lerp(y,chin.y,t)+.004f,height};
        };
        flank(g,side,marker(.13f,h),marker(.13f,h+.028f),marker(1,h+.024f),marker(1,h-.026f),
              rear ? lit(0xe91c18,.87f) : lit(0xff962a,.64f));
    }
    // Keep the plate on both ends through the detail change.
    const float x=p.length+.004f;
    if (near) {
        across(g,foot,{cut,y,.18f},Undertray);
        if (rear) across(g,{x,.31f,.542f},{x,.28f,.365f},Trim);
    }
    // Glossy enamel catches the following car's beams. Only the rear has a plate light.
    const Mat enamel{0xd8d7c7,.24f,0,rear ? .06f : 0.f};
    across(g,{x+.003f,.218f,.51f},{x+.003f,.218f,.395f},enamel);
    if (!near) return;
    const auto number=mixBits(paint.color)%100;
    const char plate[]{'P','S',' ',char('0'+number/10),char('0'+number%10)};
    g.text({x+.006f,0,.452f},{0,-1,0},Up,{plate,sizeof plate},.081f,Mat{0x182936});
    // Closed electric noses. Only the autonomous carriage and the fastback
    // carry a smoked instrument strip between the headlamps.
    if (!rear && (style==Taxi || style==Sedan)) {
        const float inner=p.width-.24f-p.lampWidth-.031f;
        const float half=style==Taxi ? .046f : .026f;
        across(g,{x,inner,.634f+half},{x,inner,.634f-half},Trim);
        if (style==Taxi)
            across(g,{x+.003f,.083f,.668f},{x+.003f,.053f,.600f},steel(0x4b6879,.16f));
    }
}

void distantBody(Geo g,const TrafficProfile& p,Mat paint) {
    const float cut=p.length-.16f, sill=p.width-.022f;
    const V3 chin{p.length,p.shoulder(),.215f}, lip{p.length,p.width-.09f,p.belt};
    // Hold the hood and lamp stations while tucking both ends into the sill.
    for (float side:{-1.f,1.f}) {
        Geo panel=g.local({},side>0 ? 0 : Pi);
        across(panel,lip,chin,paint);
        auto corner=[&](float end) {
            auto foot=panel.vertex({end*chin.x,chin.y,chin.z},{end*.48f,1,0},{},paint);
            auto top=panel.vertex({end*lip.x,lip.y,lip.z},{end*.25f,1,.24f},{},paint);
            auto base=panel.vertex({end*cut,sill,.18f},{0,1,0},{},paint);
            if (end<0) panel.face(base,foot,top);
            else panel.face(base,top,foot);
            return std::pair{base,top};
        };
        auto [a,b]=corner(-1.f);
        auto [d,c]=corner(1.f);
        panel.face(a,b,c);
        panel.face(a,c,d);
    }
    // Share the tire shoulder between the sidewall and its outward tread.
    const float r=p.radius;
    for (float end:{-1.f,1.f}) {
        Geo tire=g.local({end*p.axle,0,0},end>0 ? 0 : Pi);
        for (float side:{-1.f,1.f}) {
            const float y=side*p.width, inner=side*(p.width-.192f);
            const V3 out{0,side,0}, shoulder{1,side,-.26f}, tread{1,0,-.26f};
            auto edge=[&](float dir,float offset,V3 normal) {
                auto low=tire.vertex({dir*.5f*r,offset,0},normal,{},Undertray);
                auto high=tire.vertex({dir*.95f*r,offset,1.75f*r},normal,{},Undertray);
                return std::pair{low,high};
            };
            auto [a,b]=edge(-1,y,out);
            auto [d,c]=edge(1,y,shoulder);
            auto [f,e]=edge(1,inner,tread);
            auto face=[&](unsigned i,unsigned j,unsigned k) {
                if (side>0) tire.face(i,j,k);
                else tire.face(i,k,j);
            };
            face(a,b,c);
            face(a,c,d);
            face(d,c,e);
            face(d,e,f);
        }
    }
}

void iceLivery(Geo g,float side,V3 center,V3 up) {
    const V3 read{side,0,0}, normal=cross(up,read);
    auto point=[&](float x,float z) {return center+read*x+up*z;};
    // Butt the two enamel fields together behind the lettering.
    constexpr Mat marine{0x112b38,.39f}, ice{0xa3e4ea,.36f}, chalk{0xf0f5ed,.45f};
    g.quad(point(-1.16f,.21f),point(.64f,.21f),point(.56f,-.21f),point(-1.16f,-.21f),marine);
    g.quad(point(.64f,.21f),point(1.16f,.21f),point(1.16f,-.21f),point(.56f,-.21f),ice);
    center+=normal*.004f;
    g.quad(point(-1.09f,.14f),point(-.89f,.14f),point(-.81f,.06f),point(-1.09f,.06f),chalk);
    g.quad(point(-1.09f,.06f),point(-.81f,.06f),point(-.81f,-.14f),point(-1.09f,-.14f),chalk);
    g.text(point(-.10f,0),read,up,"RIMEHOOK",.277f,chalk);
    g.text(point(.882f,0),read,up,"ICE",.277f,marine,.54f);
}

void taxiLamp(Geo g,float roof,int detail) {
    V3 base{.10f,.335f,roof-.016f}, peak{.066f,.28f,roof+.164f};
    for (float end:{-1.f,1.f}) {
        Geo face=g.local(V3{},end>0 ? 0 : Pi);
        // Dark lettering covers about 13% of the face before the detail switch.
        across(face,peak,base,lit(0xffcb62,detail ? 1.48f : 1.7f));
        if (!detail) {
            const V3 read{0,-1,0}, rise=unit(V3{peak.x-base.x,0,peak.z-base.z});
            V3 center=(base+peak)*.5f+cross(rise,read)*.005f;
            center.y=0;
            face.text(center-read*.105f,read,rise,"TAXI",.143f,Trim,.56f);
            face.text(center+read*.177f,read,rise,"24H",.108f,Trim,.58f);
        }
    }
    V3 a{-base.x,base.y,base.z}, b{-peak.x,peak.y,peak.z};
    across(g,b,peak,Trim);
    if (detail<2) {
        for (float side:{-1.f,1.f}) flank(g,side,a,b,peak,base,Trim);
    }
}

void mirror(Geo g,V3 mount,Mat paint,bool van,bool near) {
    const float side=mount.y>0 ? 1.f : -1.f;
    Geo h=g.local(mount);
    // Sweep the camera back from the foot. The cargo cab carries a taller
    // lens to see both the curb and the far corner of the insulated box.
    const float rise=van ? .054f : .039f;
    const V3 a{-.055f,-.033f,-.014f}, b{-.044f,-.033f,.029f};
    const V3 c{.063f,-.033f,.044f}, d{.052f,-.033f,.004f};
    const V3 heel{-.110f,.236f,.061f-rise}, crown{-.100f,.263f,.061f+rise};
    const V3 brow{-.029f,.252f,.051f+rise}, chin{-.014f,.233f,.067f-rise};
    const Mat shell=van ? steel(0xac7358,.37f) : paint;
    if (!near) {
        // Collapse to a closed blade with the same reach.
        const V3 end=lerp(heel,chin,.5f);
        flank(h,side,a,b,crown,end,glass(0x284759));
        flank(h,side,b,d,end,crown,shell);
        if (side>0) h.tri(d,a,end,Trim);
        else h.tri(opposite(end),opposite(a),opposite(d),Trim);
        return;
    }
    const V3 low{-.061f,.114f,.044f-rise}, high{-.055f,.099f,.051f+rise};
    const V3 peak{.049f,.093f,.041f+rise}, lip{.063f,.105f,.056f-rise};
    flank(h,side,a,b,high,low,Trim);
    flank(h,side,b,c,peak,high,shell);
    flank(h,side,c,d,lip,peak,Trim);
    flank(h,side,d,a,low,lip,Trim);
    flank(h,side,low,high,crown,heel,glass(0x284759));
    flank(h,side,high,peak,brow,crown,shell);
    flank(h,side,lip,low,heel,chin,Trim);
    const V3 shoulder=lerp(peak,lip,.48f), tip=lerp(brow,chin,.32f);
    const V3 slit=lerp(peak,lip,.58f), lens=lerp(brow,chin,.55f);
    flank(h,side,peak,shoulder,tip,brow,shell);
    flank(h,side,shoulder,slit,lens,tip,lit(0x83baca,.24f));
    flank(h,side,slit,lip,chin,lens,glass(0x11212e));
    flank(h,side,heel,crown,brow,chin,glass(0x284759));
}

// Traffic has no local reflection probe. Pick up sky color toward the
// header and spread direct lamp highlights over the wet glass.
Mat trafficGlass(RGB tint=glass().color,float sky=0) {
    Mat pane=glass(mixColor(tint,0x57748c,sky));
    pane.glow=.065f;
    pane.metal=0;
    pane.rough=.50f;
    return pane;
}

void glazing(Geo g,V3 a,V3 b,V3 c,V3 d,RGB tint) {
    // Keep all four edges on their seals. Bow the centre only, with the
    // reflection turning across the car even on a strongly raked quarter.
    const V3 n=unit(cross(c-a,d-b));
    const V3 span=unit(d-a), rise=unit(cross(span,n));
    auto corner=[&](V3 point,float u,float v) {
        return g.vertex(point,n+rise*(.26f*(u-.5f))+span*(.42f*(v-.5f)),
                        {u,v},trafficGlass(tint,.48f*u));
    };
    const auto k=corner(a,0,0);
    corner(b,1,0);
    corner(c,1,1);
    corner(d,0,1);
    const auto center=g.vertex((a+b+c+d)*.25f+n*.015f,n,{.5f,.5f},trafficGlass(tint,.17f));
    for (unsigned i=0;i<4;++i) g.face(k+i,k+(i+1)%4,center);
}

// Join the bowed glass to the roof and hood. Split the normals at the
// rubber header and cowl so only the pane carries the reflection.
void windshield(Geo g,V3 roof,V3 hood,Mat paint) {
    const V3 lateral{0,1,0}, down=hood-roof;
    const V3 n=unit(cross(down,lateral));
    // Keep the tall cab square. The shallower the rake, the further the
    // glass rolls around the sides between the two fixed mounting seams.
    const float sweep=smooth(.65f,1.45f,down.x/-down.z);
    const float wrap=lerp(.027f,.064f,sweep);
    const float pillar=lerp(.057f,.031f,sweep);
    const RGB smoke=mixColor(0x10222d,0x091827,sweep);
    for (float s:{-1.f,-.72f,0.f,.72f,1.f}) {
        const float edge=s*s, corner=edge*edge;
        const float bevel=lerp(.052f,.123f,sweep)*corner;
        const float start=.056f+bevel, end=.964f-bevel;
        V3 top{roof.x,s*(roof.y-pillar),roof.z}, foot{hood.x,s*(hood.y-.071f),hood.z};
        V3 column[3];
        const float bow=.019f+wrap*(1-edge);
        for (int i=0;i<3;++i) {
            const float u=i*.5f, arc=4*u*(1-u);
            V3 p=lerp(roof,hood,lerp(start,end,u));
            const float width=p.y-pillar-.017f-(1-arc)*corner*.044f;
            p.y=s*width;
            column[i]=p+n*(.005f+.015f*(1-edge)+arc*bow);
            V3 tangent=down*(end-start)+n*(4*bow*(1-2*u));
            tangent.y=s*(tangent.y+4*(1-2*u)*corner*.044f);
            const V3 normal=cross(tangent,lateral*width-n*(2*s*(.015f+arc*wrap)));
            Mat pane=trafficGlass(smoke,(1-u)*(.62f-.37f*edge));
            g.vertex(column[i],normal,{u,s*.5f+.5f},pane);
        }
        V3 header=cross(column[0]-top,lateral);
        V3 cowl=cross(foot-column[2],lateral);
        auto k=g.vertex(top,header,{},Trim);
        g.vertex(column[0],header,{},Trim);
        g.vertex(column[2],cowl,{},Trim);
        g.vertex(foot,cowl,{},Trim);
        // Seven vertices per column, three glass and two per border.
        if (s!=-1) {
            for (auto j:{k-3,k-2,k,k+2}) {
                g.face(j-7,j-6,j+1);
                g.face(j-7,j+1,j);
            }
        }
        if (s==1) {
            const V3 lip=column[1]+lateral*.015f+n*.004f;
            for (float side:{-1.f,1.f}) {
                flank(g,side,top,column[0],column[1],lip,Trim);
                flank(g,side,lip,column[1],column[2],foot,Trim);
                // Match the uninterrupted roof-to-hood edge of the side glass.
                flank(g,side,roof,top,lip,hood,paint);
                if (side>0) g.tri(hood,lip,foot,paint);
                else g.tri(opposite(foot),opposite(lip),opposite(hood),paint);
            }
        }
    }
}

// Follow the same four corners through every return. Shared edges stay closed
// when the damage field moves the nose and the two wings by different amounts.
void bonnet(Geo g,Geo lid,const TrafficProfile& p,V3 cowl,V3 nose,int detail,Mat paint) {
    using Loop=std::array<V3,4>;
    auto loop=[](V3 a,V3 b) {return Loop{opposite(a),opposite(b),b,a};};
    auto join=[](Geo out,const Loop& outer,const Loop& inner,Mat finish) {
        for (int i=0;i<4;++i) {
            const int j=(i+1)%4;
            out.quad(outer[i],outer[j],inner[j],inner[i],finish);
        }
    };
    // Keep the flying part in car coordinates, independent of distance.
    const V3 rear{p.front,cowl.y-.082f,p.belt};
    const V3 front{p.length-.16f,cowl.y-.185f,p.deckHeight(p.length-.16f)};
    auto top=[&](float u,float v) {
        V3 point=lerp(rear,front,u);
        // Fold each shoulder toward the nose and fade the stamping into
        // the perimeter so the loose panel still fits the fixed opening.
        const float side=2*v-1, y=std::abs(side);
        const float ridge=lerp(.76f,.52f,u);
        const float outer=sat(4*y-3);
        const float fold=sat(y/.75f);
        point.y*=std::copysign(lerp(ridge*fold,1.f,outer),side);
        point.z+=4*u*(1-u)*(.006f+.023f*fold*fold)*(1-outer);
        return point;
    };
    auto underside=[&](float u,float v) {
        const float x=std::abs(2*u-1), y=std::abs(2*v-1);
        const float brace=smooth(.18f,0,std::abs(y-.6f*x))*smooth(1,.8f,x);
        return top(u,v)-Up*(.014f+.017f*brace);
    };
    constexpr int rows=4, columns=8;
    // Split the paint normal along each stamped ridge.
    skin(lid,paint,rows,1,[&](float u,float v){return top(u,v*.125f);});
    skin(lid,paint,rows,6,[&](float u,float v){return top(u,.125f+v*.75f);});
    skin(lid,paint,rows,1,[&](float u,float v){return top(u,.875f+v*.125f);});
    skin(lid,Trim,rows,columns,underside,true);
    auto hem=[&](V2 a,V2 b) {
        lid.quad(underside(a.x,a.y),underside(b.x,b.y),top(b.x,b.y),top(a.x,a.y),paint);
    };
    for (int i=0;i<rows;++i) {
        const float a=float(i)/rows,b=float(i+1)/rows;
        hem({a,0},{b,0});
        hem({b,1},{a,1});
    }
    for (int i=0;i<columns;++i) {
        const float a=float(i)/columns,b=float(i+1)/columns;
        hem({1,a},{1,b});
        hem({0,b},{0,a});
    }

    // Carry the seal down to a shelf above each liner, then drop between
    // the wheels. Leave the windscreen and bumper edges on the fixed shell.
    const V3 back=rear+V3{.032f,0,0}, lip{front.x-.035f,front.y,nose.z};
    const auto opening=loop(back,lip);
    if (!detail) {
        const V3 foot{cowl.x,cowl.y-.071f,cowl.z};
        const V3 mid{foot.x,0,foot.z}, knee{foot.x,foot.y*.72f,foot.z};
        auto pair=[&](V3 low,V3 high,Mat finish) {
            g.tri(low,back,high,finish);
            g.tri(opposite(high),opposite(back),opposite(low),finish);
        };
        pair(mid,knee,Trim);
        pair(knee,foot,Trim);
        pair(foot,cowl,paint);
        g.tri(mid,opposite(back),back,Trim);
    } else across(g,cowl,back,Trim);
    for (float side:{-1.f,1.f}) flank(g,side,back,lip,nose,cowl,paint);
    across(g,lip,nose,Trim);
    const float shelf=p.width-WellDepth-.016f;
    const V3 aft{back.x+.018f,shelf,back.z-.044f}, fore{lip.x-.018f,shelf,lip.z-.044f};
    const V3 base{aft.x+.036f,shelf-.036f,p.belt-.275f}, end{fore.x-.036f,base.y,base.z};
    join(g,opening,loop(aft,fore),Trim);
    join(g,loop(aft,fore),loop(base,end),Undertray);
    if (detail) {
        across(g,base,end,Trim);
        return;
    }
    // Stamp cooling ribs into the housing so they fold with the casting.
    const V3 mount=base+V3{.033f,-.094f,0}, stop=end+V3{-.034f,-.094f,0};
    const V3 cap=mount+V3{.028f,-.045f,.135f}, tip=stop+V3{-.028f,-.045f,.135f};
    join(g,loop(base,end),loop(mount,stop),Trim);
    constexpr Mat cover{0x22282e,.53f}, casting=steel(0x353d44,.54f);
    for (float side:{-1.f,1.f}) flank(g,side,mount,cap,tip,stop,casting);
    V3 left=opposite(cap), rightEdge=opposite(tip);
    auto rib=[&](float y,float lift,Mat mat) {
        const V3 next{left.x,y,cap.z+lift}, edge{rightEdge.x,y,cap.z+lift};
        g.quad(left,rightEdge,edge,next,mat);
        g.tri(opposite(mount),left,next,casting);
        g.tri(stop,edge,rightEdge,casting);
        left=next;
        rightEdge=edge;
    };
    for (float y:{-.137f,0.f,.137f}) {
        rib(y-.034f,0,cover);
        rib(y-.023f,.026f,Trim);
        rib(y+.023f,.026f,y==0 ? steel(0x86929c,.49f) : steel(0xb37953,.43f));
        rib(y+.034f,0,Trim);
    }
    rib(cap.y,0,cover);
    g.tri(opposite(mount),cap,mount,casting);
    g.tri(stop,opposite(tip),opposite(stop),casting);
}

void greenhouse(Geo g,const TrafficProfile& p,int style,int detail,Mat paint,Mesh* hood) {
    const bool van=style==Van, pod=style==Compact, taxi=style==Taxi, sedan=style==Sedan;
    const float deck=detail>=2 ? p.length : p.length-.16f;
    const V3 a{p.back,p.width-.09f,p.belt}, b{p.front,a.y,p.belt};
    // Keep the cab sign seated at the same height when the crown becomes a flat roof.
    const float headerHeight=taxi && detail>=2 ? p.roof : p.roof-.05f;
    const V3 c{p.roofBack,p.width-(van ? .145f : .235f),headerHeight}, d{p.roofFront,c.y,c.z};
    const RGB tint=pod ? 0x13314a : taxi ? 0x112930 : van ? 0x162c3a : 0x0c1623;
    const Mat visor=trafficGlass(tint,.18f);
    const V3 tail{-deck,a.y,a.z};
    const V3 foot=sedan ? V3{a.x,.431f,a.z+(detail ? 0.f : .017f)} : V3{a.x,a.y-(pod ? .196f : .055f),a.z};
    const V3 head{c.x,c.y-(pod ? .148f : sedan ? .118f : .034f),c.z};
    if (sedan && !detail) {
        // The two buttresses end at a recessed channel over the boot.
        const V3 lip{tail.x+.079f,.655f,a.z+.049f};
        across(g,tail,lip,paint);
        across(g,lip,foot,paint);
        for (float side:{-1.f,1.f}) flank(g,side,tail,lip,foot,a,paint);
    } else across(g,tail,a,paint);
    if (hood) bonnet(g,{*hood},p,b,{deck,b.y,detail ? b.z : p.deckHeight(deck)},detail,paint);
    else if (detail) across(g,b,{deck,b.y,b.z},paint);
    else {
        V3 nose{deck,b.y,p.deckHeight(deck)};
        V3 rear=b+V3{0,-.071f,0}, front=nose+V3{0,-.174f,0};
        for (float side:{-1.f,1.f}) {
            flank(g,side,rear,front,nose,b,paint);
            V3 line{0,-.011f,0};
            flank(g,side,rear+line,front+line,front,rear,Trim);
        }
        across(g,rear-V3{0,.011f,0},front-V3{0,.011f,0},paint);
    }
    if (van) across(g,a,c,paint);
    else if (detail>=2 || (detail && !sedan)) across(g,a,c,visor);
    else {
        if (detail) across(g,foot,head,visor);
        else glazing(g,opposite(foot),opposite(head),head,foot,tint);
        if (!pod) {
            for (float side:{-1.f,1.f}) flank(g,side,foot,head,c,a,paint);
        }
    }
    if (detail) across(g,d,b,trafficGlass(0x203748));
    else windshield(g,d,b,paint);

    // Fold the roof in from the same header and hatch at every distance.
    // The outer edge of the taxi projects over the boarding doors.
    const Mat roof=pod || sedan ? visor : paint;
    if (detail>=2) across(g,c,d,roof);
    else {
        constexpr Mat copper=steel(0xc58253,.36f);
        const V3 e=taxi ? c+V3{-.162f,.128f,.015f} :
                   van ? c+V3{.046f,-.049f,.05f} : c+V3{.115f,-.064f,pod ? .016f : .041f};
        const V3 f{d.x-(van ? .043f : .085f),e.y,e.z};
        const Mat rail=pod ? visor : taxi ? Trim : van ? copper : paint;
        across(g,c,e,sedan ? visor : rail);
        across(g,f,d,sedan ? visor : rail);
        for (float side:{-1.f,1.f}) flank(g,side,c,e,f,d,rail);
        if (taxi) {
            const V3 peak{-.12f,.687f,p.roof};
            across(g,e,peak,paint);
            across(g,peak,f,paint);
            g.tri(e,peak,f,paint);
            g.tri(opposite(f),opposite(peak),opposite(e),paint);
        } else if (detail) across(g,e,f,roof);
        else if (van) {
            // Recess the condenser behind the cab, flush with the insulated cap.
            const V3 back{-.57f,e.y,e.z}, front{.282f,e.y,e.z};
            const V3 inlet{back.x+.076f,.526f,e.z-.037f}, outlet{front.x-.046f,inlet.y,inlet.z};
            across(g,e,back,paint);
            across(g,back,inlet,copper);
            across(g,inlet,outlet,Trim);
            across(g,outlet,front,copper);
            across(g,front,f,paint);
            for (float side:{-1.f,1.f}) flank(g,side,back,inlet,outlet,front,paint);
            for (float x:{-.39f,-.215f,-.04f,.135f})
                across(g,{x,inlet.y,inlet.z},{x+.061f,inlet.y,e.z-.016f},steel(0x657681));
        } else {
            // A painted bridge above blue glass on the pod. Invert that
            // construction on the fastback to carry glass into the rear screen.
            const V3 rear{e.x+.069f,pod ? .321f : .511f,p.roof};
            const V3 front{f.x-.058f,pod ? .153f : .530f,p.roof};
            across(g,e,rear,visor);
            across(g,rear,front,sedan ? visor : paint);
            across(g,front,f,visor);
            for (float side:{-1.f,1.f}) flank(g,side,e,rear,front,f,pod ? visor : paint);
        }
    }
    if (van && !detail) {
        across(g,{a.x-.004f,.012f,a.z},{c.x-.004f,.012f,c.z},Trim);
        for (float z:{1.17f,1.82f}) {
            float x=lerp(a.x,c.x,(z-a.z)/(c.z-a.z))-.007f;
            for (float side:{-1.f,1.f})
                across(g.local({0,side*.676f,0}),{x,.069f,z},{x,.069f,z+.052f},steel());
        }
    }
    for (float side:{-1.f,1.f}) {
        auto window=[&](float x,float t) {
            return V3{x,lerp(a.y,c.y,t),lerp(a.z,c.z,t)};
        };
        const V3 leading=window(b.x-.127f,.055f), corner=window(d.x-.013f,.932f);
        const V3 bottom=window(van ? .35f : a.x+(pod ? .26f : taxi ? .328f : .39f),
                               van ? .068f : pod ? .293f : taxi ? .115f : .222f);
        const V3 top=window(van ? .38f : c.x+(taxi ? .228f : .071f),detail ? 1.f : van ? .91f : .932f);
        if (detail<2) {
            V3 mount=leading+V3{-.084f,.005f,.036f};
            mount.y*=side;
            mirror(g,mount,van ? Trim : paint,van,!detail);
        }
        auto triangle=[&](V3 l,V3 m,V3 r,Mat material) {
            if (side>0) g.tri(l,m,r,material);
            else g.tri(opposite(r),opposite(m),opposite(l),material);
        };
        if (detail) {
            if (van) {
                const V3 sill{doorSplit(style),a.y,a.z}, jamb{top.x,c.y,c.z};
                flank(g,side,a,c,jamb,sill,paint);
                flank(g,side,sill,jamb,d,b,visor);
            } else if (detail>=2) flank(g,side,a,c,d,b,visor);
            else {
                flank(g,side,a,c,top,bottom,pod ? Trim : paint);
                flank(g,side,bottom,top,d,b,visor);
                triangle(a,bottom,b,paint);
            }
            continue;
        }
        auto pane=[&](V3 l,V3 h,V3 r,V3 s) {
            if (side>0) glazing(g,l,h,r,s,tint);
            else glazing(g,opposite(s),opposite(r),opposite(h),opposite(l),tint);
        };
        if (pod) {
            // Turn the glass around a chamfer instead of hiding the corner
            // behind an opaque pillar. Close both ends against the body.
            triangle(a,foot,bottom,paint);
            pane(foot,head,top,bottom);
            triangle(c,top,head,Trim);
        } else flank(g,side,a,c,top,bottom,paint);
        flank(g,side,leading,corner,d,b,Trim);
        flank(g,side,top,c,d,corner,van ? paint : Trim);
        if (van) {
            V3 mid=window(-.91f,.54f);
            mid.y=(mid.y+.005f)*side;
            iceLivery(g,side,mid,unit(V3{0,side*(c.y-a.y),c.z-a.z}));
            flank(g,side,a,bottom,leading,b,paint);
            pane(bottom,top,corner,leading);
        } else {
            const V3 post=window(doorSplit(style),.055f);
            const V3 header=window(post.x+(pod ? -.17f : taxi ? .145f : -.105f),.932f);
            const V3 gap{taxi ? .052f : .022f,0,0};
            pane(bottom,top,header,post);
            flank(g,side,post,header,header+gap,post+gap,Trim);
            pane(post+gap,header+gap,corner,leading);
            const V3 split{post.x,a.y,a.z};
            const V3 low=sedan || taxi ? lerp(post,split,.54f) : post;
            flank(g,side,a,bottom,low,split,paint);
            flank(g,side,split,low,leading,b,paint);
            if (sedan || taxi) {
                triangle(bottom,post,low,steel(0xb5bdc2));
                triangle(low,post,leading,steel(0xb5bdc2));
            }
        }
    }
    if (taxi) taxiLamp(g,p.roof,detail);
}

void doorTrim(Geo g,const TrafficProfile& p,int style) {
    const float y=p.width-.017f, z=p.belt-.165f;
    const float split=doorSplit(style);
    for (float side:{-1.f,1.f}) {
        // A flush paddle under a dark finger recess. The taxi lights the grip itself.
        const Mat grip=style==Taxi ? lit(0xffedbb,.64f) : steel(0xb2c3ce);
        for (float x:{split+.078f,-.82f}) {
            if (style==Van && x<0) continue;
            flank(g,side,{x-.018f,y,z-.012f},{x+.012f,y,z+.046f},
                  {x+.20f,y,z+.046f},{x+.17f,y,z-.012f},Trim);
            flank(g,side,{x+.012f,y+.005f,z},{x+.023f,y+.002f,z+.021f},
                  {x+.164f,y+.002f,z+.021f},{x+.153f,y+.005f,z},grip);
        }
        if (style==Van) {
            // Vertical cam latch on the cargo side of the cab joint.
            const float x=split-.17f;
            flank(g,side,{x-.051f,y,z-.118f},{x-.051f,y,z+.064f},
                  {x+.051f,y,z+.064f},{x+.051f,y,z-.118f},Trim);
            flank(g,side,{x-.024f,y+.009f,z-.091f},{x-.024f,y+.003f,z+.043f},
                  {x+.024f,y+.003f,z+.043f},{x+.024f,y+.009f,z-.091f},steel(0xe09b65));
        } else if (style==Taxi) {
            // Leave the shut line in the space between words on both sides.
            g.text({split,side*y,.636f},{side,0,0},Up,"RAIN TAXI",.225f,Trim,.64f);
            const V3 mark{.69f,side*y,.636f}, r{side*.096f,0,0}, u=Up*.096f;
            g.quad(mark-r+u,mark+r*.35f+u,mark+r-u,mark-r-u,0xf0f5ed);
            g.tri(mark+r*.35f+u,mark+r+u*.35f,mark+r-u,0xf0f5ed);
        }
    }
}

void fascia(Geo g,const TrafficProfile& p,int style) {
    const float x=p.length+.008f;
    Geo tail=g.local(V3{},Pi);
    if (style==Compact) {
        across(tail,{x,.267f,.692f},{x,.267f,.648f},Trim);
        for (float side:{-1.f,1.f}) {
            Geo vent=g.local({0,side*.645f,0});
            across(vent,{x,.067f,.542f},{x,.102f,.371f},Trim);
            Geo reflector=tail.local({0,side*.607f,0});
            across(reflector,{x,.104f,.406f},{x,.097f,.373f},Mat{0x8f1922,.19f});
        }
    } else if (style==Sedan) {
        across(tail,{x,.246f,.681f},{x,.246f,.661f},steel(0xb3bbc0));
        across(g,{x,.244f,.641f},{x,.232f,.626f},steel());
        for (float side:{-1.f,1.f}) {
            Geo exhaust=tail.local({0,side*.537f,0});
            across(exhaust,{x-.011f,.108f,.318f},{x-.046f,.097f,.247f},steel(0xa9b4be));
            across(exhaust,{x-.014f,.089f,.306f},{x-.038f,.080f,.257f},Undertray);
        }
    } else if (style==Van) {
        V3 lip{x,.012f,p.belt-.072f}, crown{p.length-.16f,.012f,p.belt+.004f};
        across(tail,{-p.back+.004f,.012f,crown.z},crown,Trim);
        across(tail,crown,lip,Trim);
        across(tail,lip,{x,.012f,.55f},Trim);
        across(tail.local({0,.109f,0}),{x,.075f,.769f},{x,.075f,.721f},Trim);
    }
}

Mat throughLens(Mat lamp,float transmission) {
    if (transmission==1) return lamp;
    lamp.glow*=transmission;
    lamp.color=mixColor(0x20252b,lamp.color,transmission);
    lamp.rough=lerp(.65f,lamp.rough,transmission);
    return lamp;
}

void optics(Geo g,int style,bool rear,const TrafficCar* car,bool flash) {
    const auto& p=profiles[style];
    const float width=rear ? p.tailWidth : p.lampWidth;
    const float half=.5f*(rear ? p.tailHeight : p.lampHeight);
    const float edge=p.width-.24f, inner=edge-width;
    const float start=inner-.031f, end=edge+.097f;
    const float z=p.lampCenter(rear);
    const float x=p.length+(car ? .011f : .006f);
    const Mat lamp=rear ? lit(0xff231b,car && car->braking ? 6.f : 1.5f) : lit(0xfff2db,8.f);
    for (float side:{-1.f,1.f}) {
        // Follow the casing's slope through the indicator so the outer
        // ends of the raked strips stay inside their bezels.
        auto point=[&](float y,float h) {return V3{x,y,z+h+p.rake*((y-start)/(end-start))};};
        auto strip=[&](float a,float b,float lo,float hi,Mat m) {
            flank(g,side,point(a,lo),point(b,lo),point(b,hi),point(a,hi),m);
        };
        if (!car) {
            strip(start,end,-half-.026f,half+.026f,rear ? Mat{0x451622} : Trim);
            continue;
        }
        // Fill more of the existing recess on thin lenses. Keep the dark
        // surround and the same luminous area at every shell distance.
        const float lens=half+.012f;
        const float hand=rear ? -side : side;
        const V3 socket=p.socket(rear);
        const Mat on=throughLens(lamp,car->damage.transmission({socket.x,hand*socket.y}));
        if (style==Compact) {
            strip(inner,edge,-.034f,lens+.007f,on);
            strip(edge-.067f,edge,-lens-.009f,-.034f,on);
        } else if (style==Sedan) {
            strip(inner,edge,-lens-.008f,-.005f,on);
            strip(inner+.057f,edge,.005f,lens+.008f,on);
        } else if (style==Van && rear) {
            strip(inner-.014f,edge,-lens,-.043f,on);
            strip(inner-.014f,edge,-.019f,lens,on);
        } else {
            float gap=lerp(inner,edge,.47f);
            strip(inner,gap-.012f,-lens,lens,on);
            strip(gap+.012f,edge,-lens,lens,on);
        }
        if (flash && (car->stranded() || hand*car->indicator>0)) {
            const float h=std::min(lens,.065f);
            // The hazard lights still shine through a crushed lens.
            const float signal=car->stranded() ? 1.f : car->damage.transmission({socket.x,hand*(edge+.052f)});
            if (signal>0) {
                const Mat amber=throughLens(lit(0xff9219,5),signal);
                strip(edge+.014f,edge+.090f,-h,h,amber);
                // A fender repeater stays visible as a turning car crosses the driver's view.
                if (!rear) {
                    const V3 tip{p.axle-p.wheelLip()-.025f,p.width-.017f,p.belt-.16f};
                    const V3 base=tip-V3{.142f,0,.012f};
                    flank(g,side,base,base+Up*.038f,tip+Up*.038f,tip,amber);
                }
            }
        }
    }
}
} // namespace

void trafficShell(Geo g,int style,RGB color,int detail,Mesh* hood) {
    style=std::clamp(style,Compact,Sedan);
    const auto& p=profiles[style];
    Mat paint=lacquer(color);
    paint.metal=.30f; // Keep the pigment visible in shade against the grille and trim.
    if (detail>=2) distantBody(g,p,paint);
    else {
        runningGear(g,p,style,detail,paint);
        bumper(g,style,paint,false,!detail);
        bumper(g.local(V3{},Pi),style,paint,true,!detail);
        optics(g,style,false,nullptr,false);
        optics(g.local(V3{},Pi),style,true,nullptr,false);
    }
    greenhouse(g,p,style,detail,paint,hood);
    if (!detail) {
        doorTrim(g,p,style);
        fascia(g,p,style);
    }
}

void trafficBody(Mesh& shell,LooseParts& off,const TrafficCar& car,int detail) {
    // Work in chassis space so a crease crosses the loose panel without
    // moving another car that shares this paint and style.
    trafficShell({shell},car.style,car.color,std::max(0,detail-1),car.damage.open() ? &off[Damage::Hood] : nullptr);
    if (car.damage.revision) deform(shell,car.chassis(),car.damage,nullptr,&off,detail<2 ? .085f : .22f);
    if (detail!=1) return;
    TrafficCar ahead=car;
    ahead.steer=0; // The wheels stay like this until the next build, so a turn must not stick.
    const auto axles=trafficWheelFrames(ahead,{});
    for (int i=0;i<4;++i) if (!car.damage.detached(Damage::Corner+TrafficCar::corner(i))) shell.append(trafficWheel(car.style,car.flatAtMount(i)),axles[i]);
}

// Subpixel strips can miss every sample on a distant car. Spread the
// bumper lenses in their own plane and soften peak radiance.
// Keep the center stop lamp on the rear glass and leave road beams alone.
void trafficLamps(Mesh& out,const TrafficCar& car,double time,float spread) {
    trafficOptics({out},car,time);
    const Spec& s=car.chassis();
    for (auto& v:out.vertices) {
        if (std::abs(v.p.x)<=.5f*s.length) continue;
        const V3 socket=v.p.x>0 ? s.head : s.stop;
        // Leave room for the indicator and the top of the bumper.
        const float side=v.p.y>0 ? 1.f : -1.f;
        v.p.y+=side*spread*clamp(.8f*(std::abs(v.p.y)-socket.y),-.14f,.02f);
        v.p.z+=spread*clamp(3.f*(v.p.z-socket.z),-.15f,.02f);
        v.mat.glow/=1.f+spread;
    }
    if (car.damage.revision) deform(out,s,car.damage);
}

const Mesh& trafficWheel(int style,bool failed) {
    static const auto wheels=[] {
        std::array<std::array<Mesh,2>,std::size(profiles)> result;
        for (int i=Compact;i<=Sedan;++i)
            for (bool flat:{false,true}) result[i][flat]=roadWheel(profiles[i],i,true,flat);
        return result;
    }();
    return wheels[std::clamp(style,Compact,Sedan)][failed];
}

const Spec& TrafficCar::chassis() const {
    static const auto specs=[] {
        std::array<Spec,std::size(profiles)> result{};
        for (int i=Compact;i<=Sedan;++i) {
            const auto& p=profiles[i];
            // Both bumper faces run to full length before the corner chamfer.
            result[i]=Spec{
                .length=2*p.length,.width=2*p.width,.height=p.roof,
                .wheelbase=2*p.axle,.track=2*p.halfTrack(),.frontRadius=p.radius,.rearRadius=p.radius,
                .mass=TrafficCar{.style=i}.mass(),.frontWeight=i==Van ? .54f : .58f,
                .cg=i==Van ? .72f : .51f,.driveFront=i==Van ? 0.f : 1.f,.nose=p.length,
                .bumpers={0,0,p.shoulder(),p.shoulder()},.head=p.socket(false),.stop=p.socket(true),
                .panelCenter={.5f*(p.front+p.length-.16f),0,p.belt-.03f},
                .panelHalf={.5f*(p.length-.16f-p.front),p.width-.172f,.072f}
            };
        }
        return result;
    }();
    return specs[std::clamp(style,Compact,Sedan)];
}

float TrafficCar::halfLength() const { return profiles[std::clamp(style,Compact,Sedan)].length; }
float TrafficCar::halfWidth() const { return profiles[std::clamp(style,Compact,Sedan)].width; }
float TrafficCar::height() const { return profiles[std::clamp(style,Compact,Sedan)].roof; }

std::array<Frame,4> trafficWheelFrames(const TrafficCar& car,const Frame& body) {
    std::array<Frame,4> frames;
    int i=0;
    const auto& p=profiles[std::clamp(car.style,Compact,Sedan)];
    const float halfTrack=p.halfTrack();
    auto rotation=[&](float radius) {
        return pose({},0,float(std::remainder(-car.travelMeters/radius,2*std::numbers::pi)));
    };
    const Frame roll=rotation(p.radius);
    const float turn=std::tan(car.steer);
    for (float side:{-1.f,1.f}) {
        const float steer=std::atan(turn/(1-side*halfTrack*turn/(2*p.axle)));
        const auto orient=[&](Frame spin) {return side>0 ? spin : spin.compose(pose({},Pi));};
        const Frame spin=orient(roll);
        for (float x:{-p.axle,p.axle}) {
            const bool failed=car.flatAtMount(i);
            const float radius=failed ? failedRadius(car.chassis(),x>0) : p.radius;
            const Frame mount=pose({x,side*halfTrack,radius},x>0 ? steer : 0).compose(car.damage.lame({x,side*halfTrack},(x>0 ? 0 : 2)+(side>0 ? 1 : 0)));
            frames[i++]=body.compose(mount.compose(failed ? orient(rotation(radius)) : spin));
        }
    }
    return frames;
}

float trafficSignal(const TrafficCar& car,double time) {
    if (std::fmod(time,2./3.)>=1./3.) return 0;
    return car.stranded() ? 2.f : car.indicator; // Both sides at once.
}

void trafficOptics(Geo g,const TrafficCar& car,double time) {
    const int style=std::clamp(car.style,Compact,Sedan);
    const auto& p=profiles[style];
    const bool flash=trafficSignal(car,time)!=0;
    optics(g,style,false,&car,flash);
    optics(g.local(V3{},Pi),style,true,&car,flash);
    if (car.braking) {
        V3 base{p.back,.177f,p.belt}, top{p.roofBack,.177f,p.roof-.05f};
        V3 center=lerp(base,top,.86f)-V3{.025f,0,0};
        V3 half=unit(top-base)*.033f;
        across(g,center-half,center+half,throughLens(lit(0xff251e,6),car.damage.transmission(center.xy())));
    }
}

void trafficLights(std::vector<Lamp>& lamps,const TrafficCar& car,const Frame& frame,float fade,bool paired) {
    const auto& p=profiles[std::clamp(car.style,Compact,Sedan)];
    const float nose=p.length+.05f;
    // When the two lenses share a light, move its center toward the survivor.
    auto pair=[&](bool rear,bool separate,auto emit) {
        const V3 lens=p.socket(rear);
        const float left=car.damage.transmission(opposite(lens).xy());
        const float rightPower=car.damage.transmission(lens.xy());
        if (separate) {
            if (left>0) emit(-lens.y,left);
            if (rightPower>0) emit(lens.y,rightPower);
        } else if (left+rightPower>0) {
            emit(lens.y*(rightPower-left)/(left+rightPower),left+rightPower);
        }
    };
    pair(false,paired,[&](float y,float flux) {
        const V3 source=frame.point({nose,y,p.lampCenter(false)+p.rake*.5f});
        lamps.push_back({source,0xfff2db,36,460.f*flux*fade,
                         unit(frame.x-.055f*frame.z),19,0,paired ? .04f : .02f});
    });
    if (car.braking) pair(true,false,[&](float y,float flux) {
        lamps.push_back({frame.point({-nose,y,p.lampCenter(true)}),0xff231b,5,60.f*flux*fade,
                         unit(-frame.x-.53f*frame.z),60});
    });
}
} // namespace night

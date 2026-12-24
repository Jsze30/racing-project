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
    const int n=failed ? 32 : near ? 16 : 6;
    const V3 out{0,1,0};
    const float r=p.radius;
    auto ring=[&](int sides,float radius,float offset,Mat mat,float tilt=0.f) {
        auto start=std::uint32_t(mesh.vertices.size());
        for (int i=0;i<sides;++i) {
            V2 d=dir(Tau*i/sides-Pi*.5f);
            V3 radial{d.x,0,d.y};
            g.vertex(radial*(radius*r)+offset*out,lerp(out,radial,tilt),d,mat);
        }
        return start;
    };
    auto band=[&](unsigned a,unsigned b) {
        for (int i=0;i<n;++i) {
            int j=(i+1)%n;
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
    band(inside,tread);
    cap(inside,n,true);
    if (!near) {
        cap(tread,n);
        cap(ring(n,.58f,.099f,steel(0x89929b)),n);
        return mesh;
    }
    const float rim=style==Van ? .58f : style==Sedan ? .73f : .665f;
    if (failed) {
        // The narrow belt supports the car. Torn flaps reveal the barrel and
        // a strip of fabric, with every tip inside the rolling radius.
        const auto barrel=ring(n,rim,.036f,steel(0x50535a,.56f),1.f);
        band(tread,barrel);
        const auto bead=ring(n,rim,.078f,steel(0x50535a,.56f),1.f);
        band(barrel,bead);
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
        band(bead,cord);
        band(cord,edge);
        const auto cheek=ring(n,rim,.096f,rubber(0x14181d),.08f);
        band(edge,cheek);
        cap(cheek,n);
    } else {
        const auto cheek=ring(n,.904f,.096f,rubber(0x14181d),.08f);
        band(tread,cheek);
        cap(cheek,n);
    }
    const Mat alloy=steel(style==Van ? 0x959fa6 : 0xc1c9cc,.34f);
    band(ring(n,rim,.099f,alloy,.32f),ring(n,rim-.072f,.103f,alloy));

    int spokes=style==Sedan ? 9 : style==Taxi ? 6 : 5;
    float rake=style==Compact ? .25f : 0.f;
    for (int i=0;i<spokes;++i) {
        auto point=[&](float radius,float arc,float width,float depth) {
            V2 axis=dir(Tau*i/spokes+arc);
            V2 d=axis*radius*r+right(axis)*width;
            return V3{d.x,depth,d.y};
        };
        float width=style==Sedan ? .016f : style==Compact ? .031f : .024f;
        g.quad(point(.11f,0,-.020f,.111f),point(.11f,0,.020f,.111f),
               point(rim-.040f,rake,width,.104f),point(rim-.040f,rake,-width,.104f),alloy);
    }
    // The small center cap needs only every other sector of the rim.
    cap(ring(n/2,style==Van ? .28f : .17f,.113f,steel(0x48515b)),n/2);
    return mesh;
}

// The inner front tire sweeps beneath the floor at full steering lock.
constexpr float WellDepth=.46f;

void fender(Geo g,float side,float x,const TrafficProfile& p,Mat paint,int style) {
    constexpr int steps=8;
    const Mat arch=style==Taxi || style==Van ? Trim : paint;
    const float r=p.wheelOpening();
    const auto start=std::uint32_t(g.mesh.vertices.size());
    auto face=[&](unsigned a,unsigned b,unsigned c) {
        if (side>0) g.face(a,b,c);
        else g.face(a,c,b);
    };
    // One cross-section through the liner, rolled lip and painted fender.
    for (int i=0;i<=steps+2;++i) {
        V2 v=dir(Pi*(1-clamp(float(i-1)/steps,0,1)));
        V3 radial{v.x,0,v.y}, outward{0,side,0};
        V3 edge=V3{x,side*p.width,p.radius}+radial*r;
        if (!i || i==steps+2) edge.z=.18f;
        V3 inside=edge-outward*WellDepth;
        V3 outer=edge+radial*(p.wheelLip()-r)-outward*.022f;
        auto k=g.vertex(inside,outward,{},Undertray);
        g.vertex(inside,-radial,{},Undertray);
        g.vertex(edge,-radial,{},Undertray);
        g.vertex(edge,outward+.28f*radial,{},arch);
        g.vertex(outer,outward+.56f*radial,{},arch);
        g.vertex(outer,outward+.19f*radial,{},paint);
        g.vertex({outer.x,outer.y,p.belt-.072f},outward,{},paint);
        if (!i) continue;
        if (i>1) face(start,k-7,k);
        for (int j:{1,3,5}) {
            if (j==5 && (i==1 || i==steps+2)) continue;
            const auto a=k-7+j,b=k+j;
            face(a,a+1,b+1);
            face(a,b+1,b);
        }
    }
}

void runningGear(Geo g,const TrafficProfile& p,int style,int detail,Mat paint) {
    const float cut=p.length-.16f, y=p.width-.022f;
    const float top=p.belt-.072f;
    const float opening=p.wheelLip();
    const Mesh wheel=detail ? roadWheel(p,style,false) : Mesh{};
    for (float side:{-1.f,1.f}) {
        auto skin=[&](float a,float b) {
            flank(g,side,{a,y,.18f},{a,y,top},{b,y,top},{b,y,.18f},paint);
        };
        if (!detail) {
            const float end=p.axle-opening;
            skin(-cut,-p.axle-opening);
            skin(p.axle+opening,cut);
            // Shape the sill and stamp the door shut lines into the actual
            // surface so they stay attached when seen from a grazing angle.
            const float split=doorSplit(style);
            auto skinAt=[&](float x,float inset,float z) {
                const float span=x>split ? end-split : end+split;
                return V3{x,y-inset*(1-std::abs(x-split)/span),z};
            };
            float prev=-end;
            for (float x:{split-.005f,split+.005f,end}) {
                const bool seam=x==split+.005f;
                V3 a{prev,y,.18f},b{x,y,.18f};
                for (V2 row:{V2{.255f,.008f},V2{.34f,.046f},V2{style==Taxi ? .52f : top-.225f,0},V2{top,0}}) {
                    V3 u=skinAt(prev,row.y,row.x),v=skinAt(x,row.y,row.x);
                    flank(g,side,a,u,v,b,seam || row.x<.26f ? Trim : paint);
                    a=u; b=v;
                }
                prev=x;
            }
        } else skin(-cut,cut);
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
    float end=p.axle-opening;
    for (float sign:{-1.f,1.f}) {
        Geo cap=g.local(V3{},sign>0 ? 0 : Pi);
        across(cap,{cut,y,.18f},{p.axle+opening,y,.18f},Undertray);
        across(cap,{p.axle+opening,p.width-WellDepth,.18f},{end,p.width-WellDepth,.18f},Undertray);
        across(cap,{end,y,.18f},{end-.08f,y-.18f,.085f},Undertray);
        flank(g,sign,{-end,y,.18f},{end,y,.18f},{end-.08f,y-.18f,.085f},{-end+.08f,y-.18f,.085f},Undertray);
    }
    across(g,{end-.08f,y-.18f,.085f},{-end+.08f,y-.18f,.085f},Undertray);
}

// Recess the radiator behind the bumper. Leave a return on the lower
// edge to catch overhead light even with the front of the car in shade.
void intake(Geo g,V3 lip,V3 chin,Mat paint,int style) {
    const bool upright=style==Van || style==Taxi;
    const float width=style==Sedan ? .62f : .54f;
    V3 top{lip.x,width,.526f}, base{chin.x,width-(upright ? .025f : .085f),.365f};
    V3 upper=top+V3{-.046f,-.021f,-.013f}, lower=base+V3{-.046f,-.021f,.023f};
    // Share both painted loops and split the normals at the opening.
    const auto start=std::uint32_t(g.mesh.vertices.size());
    for (V3 v:{lip,opposite(lip),opposite(chin),chin,top,opposite(top),opposite(base),base})
        g.vertex(v,{1,0,0},{},paint);
    for (unsigned i=0;i<4;++i) {
        auto a=start+i, b=start+(i+1)%4;
        g.face(a,b,b+4);
        g.face(a,b+4,a+4);
    }
    V3 braceTop=lerp(top,upper,.65f), braceFoot=lerp(base,lower,.35f);
    braceTop.y*=.58f;
    braceFoot.y*=.58f;
    const V3 web{0,upright ? .038f : .028f,0};
    for (float side:{-1.f,1.f}) {
        flank(g,side,top,upper,lower,base,Trim);
        flank(g,side,braceTop,braceFoot,braceFoot+web,braceTop+web,Mat{0x46505a,.48f,.23f});
    }
    // Bridge the braces with the plate carrier, just proud of the inlet.
    g.box({lip.x-.014f,0,.452f},{.036f,2*braceTop.y+web.y,.136f},Trim);
    across(g,top,upper,Trim);
    across(g,upper,lower,Undertray);
    across(g,lower,base,Mat{0x35414a,.42f,.25f});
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
    across(g,chin,foot,Trim);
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
    across(g,{x+.003f,.218f,.51f},{x+.003f,.218f,.395f},Mat{0xd8d7c7,.36f});
    if (!near) return;
    const auto number=mixBits(paint.color)%100;
    const char plate[]{'P','S',' ',char('0'+number/10),char('0'+number%10)};
    g.text({x+.006f,0,.452f},{0,-1,0},Up,{plate,sizeof plate},.081f,Mat{0x182936});
    if (!rear) {
        const float grille=p.width-.24f-p.lampWidth-.045f;
        const float h=style==Van ? .774f : .727f;
        const float taper=style==Compact ? .095f : style==Sedan ? .06f : .017f;
        across(g,{x,grille,h},{x,grille-taper,.589f},Undertray);
        const Mat rib{0x65727d,.39f,.44f};
        if (style==Taxi || style==Van) {
            across(g,{x+.004f,grille-.014f,.677f},{x+.004f,grille-.014f,.651f},rib);
            across(g,{x+.005f,.016f,h},{x+.005f,.016f,.589f},Trim);
        } else {
            for (float side:{-1.f,1.f}) {
                V3 peak{x+.005f,0,style==Compact ? .665f : .694f}, tip{x+.003f,grille-.030f,.712f};
                flank(g,side,peak,peak-Up*.02f,tip-Up*.02f,tip,rib);
            }
        }
    }
}

void distantBody(Geo g,const TrafficProfile& p,Mat paint) {
    const float y=p.width-.09f, sill=p.width-.022f;
    V3 back{-p.length,y,p.belt}, nose{p.length,y,p.belt};
    V3 a{-p.length,sill,.18f}, b{p.length,sill,.18f};
    across(g,a,back,paint);
    across(g,nose,b,paint);
    for (float side:{-1.f,1.f}) flank(g,side,a,back,nose,b,paint);
    // One side and one tread per tire keep daylight under the axles.
    const float r=p.radius, outer=p.width;
    for (float x:{-p.axle,p.axle}) {
        V3 foot{x-r*.5f,outer,0}, toe{x+r*.5f,outer,0};
        V3 rear{x-r*.95f,outer,1.75f*r}, front{x+r*.95f,outer,1.75f*r};
        for (float side:{-1.f,1.f}) {
            flank(g,side,foot,rear,front,toe,Undertray);
            Geo tire=g.local({x,side*(outer-.096f),0},x>0 ? 0 : Pi);
            across(tire,{r*.95f,.096f,1.75f*r},{r*.5f,.096f,0},Undertray);
        }
    }
}

void iceLivery(Geo g,float side,V3 center,V3 up) {
    const V3 read{side,0,0}, normal=cross(up,read);
    auto point=[&](float x,float z) {return center+read*x+up*z;};
    g.quad(point(-1.16f,.225f),point(1.16f,.225f),point(1.16f,-.225f),point(-1.16f,-.225f),Trim);
    center+=normal*.004f;
    g.quad(point(-1.135f,.145f),point(-.92f,.145f),point(-.845f,.07f),point(-1.135f,.07f),0xf0f5ed);
    g.quad(point(-1.135f,.07f),point(-.845f,.07f),point(-.845f,-.145f),point(-1.135f,-.145f),0xf0f5ed);
    g.text(point(.176f,0),read,up,"Rimehook Ice",.255f,Mat{0xf0f5ed,.45f});
}

void taxiLamp(Geo g,float roof,int detail) {
    V3 base{.10f,.335f,roof-.016f}, peak{.066f,.28f,roof+.164f};
    for (float end:{-1.f,1.f}) {
        Geo face=g.local(V3{},end>0 ? 0 : Pi);
        // The dark letters cover about a tenth of the lit panel.
        across(face,peak,base,lit(0xffcb62,detail ? 1.58f : 1.7f));
        if (detail==0)
            face.text({.088f,0,roof+.076f},{0,-1,0},unit(peak-V3{base.x,peak.y,base.z}),
                      "TAXI",.137f,Mat{0x1a1c20});
    }
    V3 a{-base.x,base.y,base.z}, b{-peak.x,peak.y,peak.z};
    across(g,b,peak,Trim);
    if (detail<2) {
        for (float side:{-1.f,1.f}) flank(g,side,a,b,peak,base,Trim);
    }
}

void mirror(Geo g,V3 mount,Mat paint,bool van,bool near) {
    float side=mount.y>0 ? 1.f : -1.f;
    Geo h=g.local(mount+V3{-.037f,(near ? .144f : .106f)*side,.057f},-.28f*side);
    float z=van ? .115f : .066f;
    V3 a{-.050f,.091f,-z}, b{-.050f,.113f,z*.72f};
    V3 c{.025f,.096f,z}, d{.087f,.075f,-.018f};
    across(h,a,b,glass(0x6a8da0));
    if (!near) {
        across(h,b,d,paint);
        across(h,d,a,Trim);
        return;
    }
    across(h,b,c,paint);
    across(h,c,d,paint);
    across(h,d,a,Trim);
    for (float end:{-1.f,1.f}) flank(h,end,a,b,c,d,Trim);
    g.beam(mount-V3{0,.029f*side,.015f},mount+V3{-.036f,.111f*side,.023f},.052f,.035f,Trim);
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
    const V3 n=unit(cross(b-a,d-a));
    const V3 rise=unit(b-a), acrossPane=unit(d-a);
    const float low=std::min({a.z,b.z,c.z,d.z});
    const float high=std::max({a.z,b.z,c.z,d.z});
    g.quad(a,b,c,d,Trim);
    for (float v:{0.f,.5f,1.f}) {
        for (float u:{0.f,.5f,1.f}) {
            V3 left=lerp(a,b,.035f+.93f*u),right=lerp(d,c,.035f+.93f*u);
            V3 p=lerp(left,right,.018f+.964f*v);
            V3 normal=n+rise*(.20f*(u-.5f))+acrossPane*(.32f*(v-.5f));
            float height=(p.z-low)/(high-low);
            Mat pane=trafficGlass(tint,.53f*sat(height));
            const float bow=(u==.5f && v==.5f) ? .015f : .003f;
            auto k=g.vertex(p+n*bow,normal,{u,v},pane);
            if (!u || !v) continue;
            g.face(k-4,k-3,k);
            g.face(k-4,k,k-1);
        }
    }
}

// Join the bowed glass to the roof and hood. Split the normals at the
// rubber header and cowl so only the pane carries the reflection.
void windshield(Geo g,V3 roof,V3 hood,Mat paint) {
    const V3 lateral{0,1,0}, down=hood-roof;
    const V3 n=unit(cross(down,lateral));
    constexpr float wrap=.034f, bow=.030f;
    for (float s:{-1.f,-.72f,0.f,.72f,1.f}) {
        const float edge=s*s, corner=edge*edge;
        const float start=.083f+.038f*corner, end=.94f-.082f*corner;
        V3 top{roof.x,s*(roof.y-.052f),roof.z}, foot{hood.x,s*(hood.y-.071f),hood.z};
        V3 column[3];
        for (int i=0;i<3;++i) {
            const float u=i*.5f;
            V3 p=lerp(roof,hood,lerp(start,end,u));
            const float width=p.y-.066f-(i==1 ? 0.f : .022f*corner);
            p.y=s*width;
            column[i]=p+n*(.01f+wrap*(1-edge)+4*bow*u*(1-u));
            V3 tangent=down*(end-start)+n*(4*bow*(1-2*u));
            tangent.y*=s;
            V3 normal=cross(tangent,lateral*width-n*(2*wrap*s));
            Mat pane=trafficGlass(0x0c1620,(1-u)*(.53f-.26f*edge));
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
            V3 mid=lerp(roof,hood,.5f), lip=column[1]+V3{0,.018f,0}+n*.006f;
            for (float side:{-1.f,1.f}) {
                flank(g,side,top,column[0],column[1],lip,Trim);
                flank(g,side,lip,column[1],column[2],foot,Trim);
                flank(g,side,roof,top,lip,mid,paint);
                flank(g,side,mid,lip,foot,hood,paint);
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
        point.y*=2*v-1;
        return point;
    };
    auto underside=[&](float u,float v) {
        const float x=std::abs(2*u-1), y=std::abs(2*v-1);
        const float brace=smooth(.18f,0,std::abs(y-.6f*x))*smooth(1,.8f,x);
        return top(u,v)-Up*(.014f+.017f*brace);
    };
    constexpr int rows=6, columns=12;
    skin(lid,paint,rows,columns,top);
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
    for (int i=-2;i<=2;++i) {
        rib(i*.072f-.018f,0,cover);
        rib(i*.072f-.011f,.014f,Trim);
        rib(i*.072f+.011f,.014f,steel(0x80868a,.53f));
        rib(i*.072f+.018f,0,Trim);
    }
    rib(cap.y,0,cover);
    g.tri(opposite(mount),cap,mount,casting);
    g.tri(stop,opposite(tip),opposite(stop),casting);
}

void greenhouse(Geo g,const TrafficProfile& p,int style,int detail,Mat paint,Mesh* hood) {
    const bool van=style==Van;
    const float deck=detail>=2 ? p.length : p.length-.16f;
    V3 a{p.back,p.width-.09f,p.belt}, b{p.front,a.y,p.belt};
    V3 c{p.roofBack,p.width-(van ? .145f : .235f),p.roof-.05f}, d{p.roofFront,c.y,c.z};
    V3 e{c.x+.066f,c.y-.063f,p.roof}, f{d.x-.066f,e.y,e.z};
    if (detail>=2) {
        e=c;
        f=d;
    }
    across(g,{-deck,a.y,a.z},a,paint);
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
    auto screen=[&](V3 start,V3 end,RGB tint) {
        if (detail>=2) {
            across(g,start,end,trafficGlass(tint));
            return;
        }
        across(g,start,end,paint);
        V3 inset=unit(cross(end-start,V3{0,1,0}))*.005f;
        inset.y=-.057f;
        V3 foot=lerp(start,end,.042f)+inset, head=lerp(start,end,.963f)+inset;
        if (detail) across(g,foot,head,trafficGlass(tint));
        else glazing(g,opposite(foot),opposite(head),head,foot,tint);
    };
    if (van) across(g,a,c,paint);
    else screen(a,c,0x122333);
    if (detail) screen(d,b,0x203748);
    else windshield(g,d,b,paint);
    Mat roof=style==Compact ? lacquer(0x202933) : paint;
    V3 peak{-.12f,e.y+.027f,p.roof};
    if (!detail) {
        e.z-=van ? .011f : .032f;
        f.z=e.z;
        across(g,e,peak,roof);
        across(g,peak,f,roof);
    } else across(g,e,f,roof);
    if (detail<2) {
        across(g,c,e,paint);
        across(g,f,d,paint);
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
        flank(g,side,a,c,d,b,detail>=2 && !van ? trafficGlass() : paint);
        if (detail==1) flank(g,side,c,e,f,d,paint);
        if (!detail) {
            V3 rail{peak.x,c.y+.014f,peak.z-.031f};
            flank(g,side,c,e,peak,rail,paint);
            flank(g,side,rail,peak,f,d,paint);
            if (side>0) g.tri(c,rail,d,paint);
            else g.tri(opposite(d),opposite(rail),opposite(c),paint);
        }
        if (detail>=2 && !van) continue;
        auto window=[&](float x,float t) {
            return V3{x,lerp(a.y,c.y,t)+.005f,lerp(a.z,c.z,t)};
        };
        V3 leading=window(b.x-.127f,.055f), corner=window(d.x-.013f,.932f);
        V3 bottom=window(van ? .35f : a.x+(style==Compact ? .35f : .21f),style==Compact ? .18f : .068f);
        V3 top=window(van ? .38f : c.x+.11f,.91f);
        if (detail<2) {
            V3 mount=leading+V3{-.084f,0,.036f};
            mount.y*=side;
            mirror(g,mount,van ? Trim : paint,van,!detail);
        }
        if (detail) {
            flank(g,side,bottom,top,corner,leading,trafficGlass());
            continue;
        }
        auto pane=[&](V3 l,V3 h,V3 r,V3 s,RGB tint) {
            if (side>0) glazing(g,l,h,r,s,tint);
            else glazing(g,opposite(s),opposite(r),opposite(h),opposite(l),tint);
        };
        if (van) {
            V3 mid=window(-.91f,.54f);
            mid.y*=side;
            iceLivery(g,side,mid,unit(V3{0,side*(c.y-a.y),c.z-a.z}));
            pane(bottom,top,corner,leading,0x21394a);
        } else {
            V3 post=window(doorSplit(style),.065f), header=window(-.205f,.978f);
            V3 gap{.045f,0,0};
            pane(bottom,top,header-gap,post-gap,0x101d2e);
            flank(g,side,post-gap,header-gap,header+gap,post+gap,Trim);
            pane(post+gap,header+gap,corner,leading,0x21394a);
            if (style==Sedan || style==Taxi) {
                V3 lower{0,.001f,-.019f};
                flank(g,side,bottom+lower,bottom,post,post+lower,steel(0xb5bdc2));
                flank(g,side,post+lower,post,leading,leading+lower,steel(0xb5bdc2));
            }
        }
    }
    if (style==Taxi) taxiLamp(g,detail ? e.z : peak.z,detail);
    if (style==Compact && !detail) {
        V3 tip{c.x-.143f,c.y,c.z+.015f}, bottom=tip-Up*.041f;
        across(g,tip,e,Trim);
        across(g,bottom,tip,Trim);
        across(g,c,bottom,Trim);
        for (float side:{-1.f,1.f}) flank(g,side,bottom,tip,e,c,Trim);
    }
}

void doorTrim(Geo g,const TrafficProfile& p,int style) {
    const float y=p.width-.017f, z=p.belt-.165f;
    const float split=doorSplit(style);
    for (float side:{-1.f,1.f}) {
        for (float x:{split+.078f,-.82f}) {
            if (style==Van && x<0) continue;
            flank(g,side,{x,y,z},{x+.022f,y,z+.034f},{x+.18f,y,z+.034f},{x+.16f,y,z},steel());
        }
        if (style==Taxi) {
            const float h=.102f;
            for (int i=0;i<10;++i) {
                float x=(i-5)*h, base=.534f+(i%2)*h;
                flank(g,side,{x,y+.003f,base},{x,y+.003f,base+h},
                      {x+h,y+.003f,base+h},{x+h,y+.003f,base},Trim);
            }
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
    const float z=p.lampCenter(rear);
    const float x=p.length+(car ? .011f : .006f);
    const Mat lamp=rear ? lit(0xff231b,car && car->braking ? 6.f : 1.5f) : lit(0xfff2db,8.f);
    for (float side:{-1.f,1.f}) {
        auto strip=[&](float start,float end,float lo,float hi,Mat m) {
            auto point=[&](float y,float h) {return V3{x,y,z+h+p.rake*sat((y-inner)/width)};};
            V3 a=point(start,lo),b=point(end,lo);
            if (side>0) g.quad(a,b,point(end,hi),point(start,hi),m);
            else g.quad(opposite(b),opposite(a),opposite(point(start,hi)),opposite(point(end,hi)),m);
        };
        if (!car) {
            strip(inner-.031f,edge+.097f,-half-.026f,half+.026f,rear ? Mat{0x451622} : Trim);
            continue;
        }
        // Keep the same luminous area and signature at every shell distance.
        const float hand=rear ? -side : side;
        const V3 socket=p.socket(rear);
        const Mat on=throughLens(lamp,car->damage.transmission({socket.x,hand*socket.y}));
        if (style==Compact) {
            strip(inner,edge,-.014f,half+.005f,on);
            strip(edge-.067f,edge,-half-.009f,-.014f,on);
        } else if (style==Sedan) {
            strip(inner,edge,-half-.006f,-.008f,on);
            strip(inner+.057f,edge,.008f,half+.006f,on);
        } else if (style==Van && rear) {
            strip(inner,edge,-half,-.048f,on);
            strip(inner,edge,-.014f,half,on);
        } else {
            float gap=lerp(inner,edge,.47f);
            strip(inner,gap-.012f,-half,half,on);
            strip(gap+.012f,edge,-half,half,on);
        }
        if (flash && hand*car->indicator>0) {
            float h=std::min(half,.06f);
            const float signal=car->damage.transmission({socket.x,hand*(edge+.052f)});
            if (signal>0) strip(edge+.017f,edge+.087f,-h,h,throughLens(lit(0xff9219,5),signal));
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

void trafficBody(Mesh& shell,Mesh& lid,const TrafficCar& car,double time,int detail) {
    // Work in chassis space so a crease crosses the optics and the loose
    // panel without moving another car that shares this paint and style.
    trafficShell({shell},car.style,car.color,detail,car.damage.detached() ? &lid : nullptr);
    trafficOptics({shell},car,time);
    if (!car.damage.revision) return;
    deform(shell,car.chassis(),car.damage);
    if (!lid.empty()) deform(lid,car.chassis(),car.damage);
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
            const Frame mount=pose({x,side*halfTrack,radius},x>0 ? steer : 0);
            frames[i++]=body.compose(mount.compose(failed ? orient(rotation(radius)) : spin));
        }
    }
    return frames;
}

float trafficSignal(const TrafficCar& car,double time) {
    return std::fmod(time,2./3.)<1./3. ? car.indicator : 0.f;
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
        V3 half=unit(top-base)*.025f;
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

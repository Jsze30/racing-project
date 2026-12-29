#include "NSAirwork.h"

namespace night {
namespace {
using skyport::Craft;
using skyport::Kind;
using namespace airwork;

constexpr V3 Forward{1,0,0}, Starboard{0,1,0};
constexpr Mat Carbon{0x222831,.44f,.23f},Seal{0x11161b,.72f},Nickel=steel(0xbbbdba,.27f);
constexpr Mat Signal{0xffb322,.34f,.16f}, China{0xf1eee1,.34f,.12f};

// The pilot, beacon and navigation lights live at these hard points in every detail level.
// The main and nose pivots also give the footprint of fixed skids, floats and trucks.
constexpr Fittings mounts(Craft craft,RGB color,V3 eye,float chin,V3 tip,V3 tail,V3 main,V3 nose,float radius) {
    const auto& a=skyport::airframe(craft);
    Fittings f{};
    f.paint=color;
    f.eye=eye;
    f.tip=tip;
    f.tail=tail;
    f.main=main;
    f.nose=nose;
    f.mainRadius=radius;
    f.noseRadius=radius*.82f;
    f.lamp={a.nose-.05f,0,chin};
    const float r=clamp(.029f*a.height,.08f,.185f);
    f.muzzle=f.lamp+V3{.157f,1.93f*r,.08f*r};
    f.coats={0x182636,0xeff0e6,0x087b81,0xd24425};
    f.crew=false;
    return f;
}
constexpr Fittings HelicopterMounts[]{
    mounts(Craft::Bell47,0xdf3326,{1.26f,-.32f,1.67f},.91f,{-5.57f,1.12f,1.67f},{-8.05f,0,2.25f},{-.76f,1.07f,.79f},{1.37f,0,.65f},.055f),
    mounts(Craft::MD500,0x54714b,{1.36f,-.31f,1.68f},.88f,{-6.16f,1.27f,2.59f},{-6.21f,0,2.65f},{-.74f,1.02f,.87f},{1.23f,0,.72f},.052f),
    mounts(Craft::Bell206,0xebe7cd,{1.79f,-.35f,2.01f},1.03f,{-5.65f,1.3f,1.84f},{-7.83f,0,3.13f},{-1.05f,1.12f,1.f},{1.77f,0,.95f},.057f),
    mounts(Craft::Cabri,0x2784c2,{1.19f,-.29f,1.58f},.74f,{-4.59f,1.05f,1.41f},{-5.95f,0,2.49f},{-.72f,.92f,.72f},{1.07f,0,.65f},.05f),
    mounts(Craft::Pika,0xf9a718,{.92f,0,1.58f},.72f,{-3.15f,1.18f,1.41f},{-3.29f,1.15f,2.13f},{-.65f,.84f,.72f},{.96f,0,.66f},.05f),
    mounts(Craft::Tanager,0x29726b,{1.8f,-.36f,2.15f},1.2f,{-5.65f,1.47f,2.06f},{-7.12f,0,3.37f},{-1.06f,1.15f,1.17f},{1.67f,0,1.12f},.21f),

    mounts(Craft::H130,0x892644,{2.05f,-.39f,2.02f},1.08f,{-5.97f,1.62f,2.14f},{-8.09f,0,3.54f},{-1.07f,1.26f,.94f},{1.68f,0,.91f},.06f),
    mounts(Craft::A109,0x214969,{2.28f,-.37f,1.87f},.93f,{-6.55f,1.56f,1.87f},{-8.47f,0,3.43f},{-1.09f,1.16f,.88f},{2.55f,0,.74f},.235f),
    mounts(Craft::S97,0x58615e,{2.75f,-.38f,1.82f},.88f,{-6.41f,2.06f,1.95f},{-6.59f,2.18f,3.12f},{-1.43f,1.27f,.93f},{2.76f,0,.79f},.257f),
    mounts(Craft::Katana,0xbc1726,{2.74f,0,1.59f},.69f,{-.61f,3.43f,1.42f},{-6.46f,1.86f,2.7f},{-1.72f,1.05f,.75f},{2.72f,0,.63f},.215f),
    mounts(Craft::Sailfin,0x30aeb7,{1.59f,0,1.74f},.86f,{-5.16f,1.32f,1.5f},{-7.19f,0,3.16f},{-.94f,.92f,.84f},{1.36f,0,.79f},.05f),
    mounts(Craft::Razorwing,0xe7bd31,{1.83f,0,1.59f},.72f,{-.24f,2.87f,1.08f},{-7.05f,0,2.94f},{-1.26f,1.15f,.76f},{1.92f,0,.7f},.21f),

    mounts(Craft::H145,0xe6c32e,{2.28f,-.42f,2.13f},1.16f,{-5.88f,1.63f,2.24f},{-7.84f,0,3.79f},{-1.29f,1.35f,1.04f},{1.98f,0,.95f},.069f),
    mounts(Craft::Dolphin,0xf05822,{2.76f,-.43f,2.16f},1.12f,{-6.7f,1.73f,2.05f},{-8.89f,0,4.02f},{-1.34f,1.36f,1.03f},{2.87f,0,.87f},.275f),
    mounts(Craft::Jayhawk,0xe3e6de,{3.96f,-.52f,2.47f},1.27f,{-9.23f,2.15f,2.75f},{-10.61f,0,4.61f},{2.15f,1.79f,1.32f},{-6.41f,0,2.22f},.36f),
    mounts(Craft::AW139,0xb92d26,{3.23f,-.45f,2.44f},1.3f,{-7.7f,1.93f,2.51f},{-9.93f,0,4.74f},{-1.81f,1.55f,1.16f},{3.25f,0,.92f},.32f),
    mounts(Craft::Ka32,0xe6952e,{3.26f,-.53f,2.64f},1.36f,{-6.66f,2.42f,2.68f},{-6.93f,2.42f,4.06f},{-1.9f,1.79f,1.24f},{2.95f,1.27f,1.07f},.338f),
    mounts(Craft::Puffin,0xf5e8be,{3.42f,-.5f,2.88f},1.45f,{-7.9f,2.34f,2.63f},{-9.95f,0,4.97f},{-1.43f,1.85f,1.27f},{2.85f,0,1.28f},.35f),

    mounts(Craft::Chinook,0x67684d,{6.36f,-.58f,2.85f},1.48f,{-3.82f,1.99f,1.36f},{-6.411f,0,4.997f},{-4.51f,1.73f,1.24f},{4.55f,1.68f,1.17f},.37f),
    mounts(Craft::KingStallion,0x697983,{5.28f,-.66f,3.52f},1.8f,{-13.41f,3.68f,4.36f},{-16.1f,0,7.64f},{-3.2f,2.42f,1.68f},{4.65f,0,1.3f},.49f),
    mounts(Craft::Skycrane,0xe5591d,{4.88f,-.53f,2.39f},1.16f,{-12.33f,2.42f,3.58f},{-15.35f,0,5.72f},{-2.83f,2.96f,3.48f},{4.73f,0,1.02f},.455f),
    mounts(Craft::Mi26,0xd8deda,{6.15f,-.72f,3.81f},1.98f,{-17.45f,4.01f,4.64f},{-21.54f,0,7.99f},{-4.2f,2.93f,1.9f},{5.22f,0,1.51f},.585f),
    mounts(Craft::Ironclad,0x345362,{4.68f,-.65f,3.39f},1.68f,{-9.89f,3.66f,3.34f},{-10.26f,3.92f,5.61f},{-3.77f,2.61f,1.62f},{3.87f,2.44f,1.52f},.456f),
    mounts(Craft::Crossbill,0xda9b2a,{5.46f,-.58f,2.71f},1.32f,{-3.4f,2.39f,1.32f},{-6.58f,0,5.389f},{-4.78f,2.1f,1.58f},{4.33f,1.84f,1.39f},.395f)
};
static_assert(std::size(HelicopterMounts)==int(Craft::Crossbill)-int(Craft::Bell47)+1);

struct HelicopterBuilder {
    Aircraft& out;
    Craft craft;
    Mat paint,trim,belly;
    int detail,livery;
    Geo g{out.body};
    const skyport::Airframe& a=skyport::airframe(craft);
    const Fittings& f=HelicopterMounts[int(craft)-int(Craft::Bell47)];
    bool heavy=a.kind==Kind::Heavy,rescue=a.kind==Kind::Rescue,sport=a.kind==Kind::Sport;
    float width=0;
    int steps(int near,int mid,int far) const {return detail==0 ? near : detail==1 ? mid : far;}

    void cabin(float aft,float shoulder,float half,float roof,float base,float square,
               float join,float neck,float rake,int windows);
    void crew();
    void chin();
    void rotorHead(V3 hub,V3 axis,float radius,int blades,float turn,float chord,float phase);
    void mainRotor(float x,float roof,float height,int blades,float chord,float turn=1,float phase=0);
    void turbine(V3 inlet,float length,float radius);
    void boom(V3 root,V3 end,float rootRadius,float endRadius);
    void stabilizer(float x,float z,float chord,bool endplates=false);
    void tailRotor(float x,float z,float r,int count,bool duct);
    void skids();
    void floats();
    void wheels();
    void hoist(float x,float z);
    void sideTank(V3 center,V3 size,Mat shell);
    void compound(float x,float z,float radius);
    void tandem(float front,float rear,float roof,int blades);
    void truss();
    void crane();
    void cargo(float x,float length,float bottom,float top,float half);
    void build();
};

// Aft cap, shoulder of the passenger compartment, cockpit and bow are separate stations.
// The loft shares the glass edges with the shell, including the curved roof lights and foot windows.
void HelicopterBuilder::cabin(float aft,float shoulder,float half,float roof,float base,float square,
                              float join,float neck,float rake,int windows) {
    width=half;
    const float eye=f.eye.x,n=a.nose,bow=n-eye,depth=roof-base;
    const float door=eye-std::min(.72f,.45f*bow),post=eye+.28f*bow;
    const bool bubble=craft==Craft::Bell47 || craft==Craft::Cabri || craft==Craft::MD500 || craft==Craft::Pika;
    const bool lower=bubble || rescue || heavy || craft==Craft::Bell206 || craft==Craft::Tanager;
    const float sill=lerp(base,roof,sport ? .49f : .46f);
    const float front=lerp(eye,n,bubble ? .949f : .93f-.32f*rake);
    const float noseLine=f.lamp.z+(bubble ? .28f : .16f)*depth;
    const auto ring=[&](float x) {
        const float u=sat((x-eye)/bow);
        const float q=std::sqrt(sat(1-u*u));
        const float cap=1-smooth(aft,shoulder,x),bend=smooth(shoulder,eye,x);
        const float h=lerp(half*(1-.065f*bend),neck,cap);
        const float crown=lerp(roof,join+neck,cap),keel=lerp(base,join-neck,cap);
        const float mid=lerp(sill,join,cap);
        const float top=lerp(noseLine,crown,q*(1-rake*smooth(.02f,.94f,u)));
        const float low=lerp(noseLine,keel,q*(1-.23f*rake*u));
        const float waist=lerp(noseLine,mid,q*(1-.56f*rake*u));
        return Ring{std::max(.003f,h*q*(1-.62f*rake*u)),top+.003f,waist,low-.003f,
                    lerp(square,2.f,std::max(cap,u))};
    };
    const auto shape=loft(ring);
    // The dorsal antenna sits behind the engine deck, where the roof starts down into the boom.
    if (detail<2 && (rescue || heavy || craft==Craft::Bell206) &&
        craft!=Craft::Chinook && craft!=Craft::Crossbill && craft!=Craft::Skycrane) {
        const float x=lerp(aft,shoulder,.56f);
        const V3 foot{x,0,ring(x).top};
        const float length=.177f*half;
        g.ellipsoid(foot,{1.36f*length,.58f*length,.39f*length},Carbon,steps(14,8,5),steps(6,4,3));
        fin(g,{foot+Forward*(.8f*length),foot+V3{-.2f*length,0,length*1.22f},
            length,.37f*length,.18f*length,.091f*length},detail,belly,belly);
    }
    const float top=bubble ? .115f : sport ? .152f : .214f;
    const float bottom=bubble ? .677f : sport ? .488f : .52f;
    const auto line=[&](int j,float x) {
        const float blend=smooth(eye+.07f*bow,post+.14f*bow,x);
        const float edge=lerp(top,.013f,blend);
        const float foot=bottom-.07f*smooth(post,front,x);
        const float stripe=.755f-(bubble ? .04f : .1f)*smooth(door,shoulder,x)+.033f*smooth(eye,n,x);
        switch (j) {
            case 0: return 0.f;
            case 1: return edge;
            case 2: return foot;
            case 3: return lerp(foot,stripe,.16f);
            case 4: return stripe;
            case 5: return stripe+(sport ? .034f : .059f);
            default: return 1.f;
        }
    };
    const Mat glazing=detail ? glass(0x153041) : clear(bubble ? 64 : 82);
    const Mat smoke=detail ? glass(0x162834) : clear(115);
    const float cuts[]{aft,shoulder,door,post,front,n-.045f*bow,n};
    const auto finish=[&](int i,int j) -> const Mat* {
        if (i==2 || i==3) {
            if (j==1) return &glazing;
            if (lower && j==3) return &smoke;
            if (i==2 && j==0 && (rescue || craft==Craft::Bell206)) return &smoke;
        }
        if (j==4) return &trim;
        if (j==5) return livery==3 ? &paint : &belly;
        if (livery==1 && j==0) return &belly;
        if (livery==2 && i==0) return &trim;
        if (livery==3 && j==3) return &belly;
        if (livery==4 && i==5) return &belly;
        return &paint;
    };
    for (float s : {-1.f,1.f}) {
        const bool flip=s<0;
        const auto p=[&](float x,float v) {V3 q=shape(x,v); q.y*=s; return q;};
        plates(g,p,cuts,6,line,detail==0 ? .104f*half : detail==1 ? .29f*half : .75f*half,
               steps(32,15,7),finish,flip);
        if (!detail) {
            const auto lining=[&](float x,float v) {
                const V3 axis{x,0,ring(x).mid};
                return lerp(axis,p(x,v),.975f);
            };
            plates(g,lining,std::span{cuts}.subspan(2),6,line,.173f*half,21,[&](int i,int j)->const Mat* {
                const Mat* m=finish(i+2,j);
                if (m==&glazing || m==&smoke) return nullptr;
                return j<2 ? &Carbon : &Seal;
            },!flip);
        }
        const int stepsAround=steps(32,14,7);
        for (int i=0;i<stepsAround;++i) {
            const V3 a0=p(aft,float(i)/stepsAround),b0=p(aft,(i+1.f)/stepsAround);
            if (!flip) g.tri({aft,0,join},a0,b0,paint);
            else g.tri({aft,0,join},b0,a0,paint);
        }
        // The glazing corners share a black gasket, with the door post standing proud of it.
        const auto edge=[&](int j,float xa,float xb,float gauge,Mat m) {
            const int k=steps(18,7,3);
            for (int i=0;i<k;++i) {
                const float x=lerp(xa,xb,float(i)/k),y=lerp(xa,xb,(i+1.f)/k);
                g.tube(p(x,line(j,x)),p(y,line(j,y)),gauge,m,steps(6,4,3),false);
            }
        };
        if (detail<2) {
            for (int j : {1,2}) edge(j,door,front,.022f*half,Seal);
            if (lower) edge(4,door,front,.019f*half,Seal);
            for (float x : {door,post,front}) {
                const float lo=line(lower ? 4 : 2,x);
                const float w=(x==post ? .067f : .051f)*half;
                seam(g,p,flip,{x,line(1,x)},{x,lo},w*1.5f,Seal,.014f);
                seam(g,p,flip,{x,line(1,x)},{x,lo},w,x==front ? Carbon : paint,.021f);
            }
            if (rescue || craft==Craft::Bell206) seam(g,p,flip,{door,.025f},{post,.022f},.055f,paint);
            if (!detail) {
                // Door skin, latch pocket, hinge pins, sill and a pair of windshield wipers.
                groove(g,p,flip,{{door,top},{door,.737f},{post-.1f,.749f},{post,bottom}},.014f,Seal,.009f);
                const float x=door+.14f;
                const V3 pull=p(x,.588f)+Starboard*(s*.025f);
                g.ellipsoid(pull,{.119f,.025f,.041f},Seal,10,5);
                g.beam(pull+V3{-.082f,s*.029f,0},pull+V3{.08f,s*.029f,.008f},.034f,.028f,Nickel);
                for (float v : {.317f,.61f}) {
                    const V3 h=p(post,v);
                    g.tube(h-Up*.052f,h+Up*.052f,.024f,Nickel,8);
                }
                const auto glassAt=[&](float u,float v) {
                    const float q=lerp(post,front,u);
                    return p(q,v)+facing(p,q,v,flip)*.038f;
                };
                const V3 pivot=glassAt(.16f,.46f),elbow=glassAt(.52f,.35f);
                g.tube(pivot,elbow,.012f,Carbon,6);
                g.tube(elbow,glassAt(.68f,.24f),.011f,Alloy,6);
                for (int i=0;i<6;++i)
                    g.tube(glassAt(.38f+.087f*i,.36f-.035f*i),glassAt(.467f+.087f*i,.325f-.035f*i),.014f,Seal,5);
                rivets(g,p,flip,{shoulder,.843f},{door,.843f},13,.012f,Nickel,.009f);
            }
        }
        // A long sliding door can contain two framed windows. Freighters carry round port lights.
        if (windows>0) {
            const float pitch=(door-shoulder)/windows;
            const bool round=craft==Craft::Chinook || craft==Craft::Mi26;
            for (int i=0;i<windows;++i) {
                const float x=door-(i+.5f)*pitch;
                const float rx=std::min(.405f*pitch,(round ? .154f : .32f)*depth);
                const float rz=std::min((round ? 1.f : 1.18f)*rx,(round ? .154f : .213f)*depth);
                const float center=round ? .418f : .373f;
                const auto window=[&](float inset,Mat m,float lift) {
                    const float z=p(x,center).z,exponent=round ? 2.f : 6.f;
                    skin(g,m,steps(5,3,1),steps(14,8,4),[&](float u,float v) {
                        const float h=std::sin(Pi*(v-.5f));
                        const float reach=std::pow(sat(1-std::pow(std::abs(h),exponent)),1/exponent);
                        const float q=x+(rx-inset)*(2*u-1)*reach;
                        return p(q,girth(ring(q),z-(rz-inset)*h))+Starboard*(s*lift);
                    },flip);
                };
                if (!detail) window(0,Seal,.023f);
                window(detail ? 0 : .045f*std::min(half,1.5f),glass(0x132936,.46f),detail ? .045f : .043f);
            }
            if (detail<2) {
                const float back=door-std::min(windows,heavy ? 1 : 2)*pitch;
                outline(g,p,flip,{back,.176f},{door-.045f,.75f},.021f,Seal,.014f);
                if (rescue || heavy) {
                    const V3 rail=p(back,.66f)+Starboard*(s*.045f);
                    const float length=door-back-.08f;
                    g.box(rail+Forward*(.5f*length),{length,.063f,.05f},Dark);
                    g.box(rail+Forward*(.5f*length)+Up*.015f,{length,.067f,.014f},Nickel);
                    const V3 latch=p(door-.19f,.57f)+Starboard*(s*.029f);
                    g.box(latch,{.11f,.034f,.2f},Seal);
                    g.beam(latch-Up*.074f,latch+Up*.074f,.038f,.047f,Signal);
                }
            }
        }
        if (detail<2 && door-shoulder>.92f) {
            // Non-slip walkways and lift points on the roof. The stripes fall away aft of the sliding doors.
            const float start=lerp(shoulder,door,.055f),end=lerp(shoulder,door,.907f);
            if (heavy || rescue) {
                overlay(g,Carbon,p,flip,{start,.098f},{end,.149f},steps(16,7,3),3,.016f);
                if (!detail) {
                    const int strips=std::max(4,int((end-start)*3));
                    for (int i=0;i<strips;++i) {
                        const float x=lerp(start,end,(i+.5f)/strips);
                        seam(g,p,flip,{x,.103f},{x,.145f},.014f,Alloy,.022f);
                    }
                    for (float x : {start,end}) {
                        const V3 eyelet=p(x,.126f);
                        g.torus(eyelet,Starboard,.064f,.015f,Signal,12,5);
                    }
                }
            }
            const int bars=rescue ? 3 : sport || livery==3 ? 2 : 1;
            const auto slash=[&](float u,float v) {
                const float t=lerp(.098f,.648f,v);
                return p(shoulder-(.221f-u*.17f+(1-v)*.239f)*(shoulder-aft),t);
            };
            for (int i=0;i<bars;++i) {
                const float q=float(i)/bars;
                overlay(g,(i==0 || rescue) && livery!=2 ? trim : belly,slash,flip,{q,0},{q+.66f/bars,1},2,steps(22,12,5),.019f);
            }
        }
        if (detail) continue;
        const float panel=shoulder+.4f*(door-shoulder);
        if (door-shoulder>.91f) {
            std::string_view legend=rescue ? "RESCUE" : heavy ? "LIFT" : sport ? "RACING" : "AIR";
            const float em=std::min(.165f*half,.37f*(door-shoulder)/legend.size());
            script(g,p,flip,{panel,.588f},{s*em,0},{0,-.055f},legend,livery==2 || paint.color==0xe3e6de ? Carbon : China,4,.026f);
        }
        for (float v : {.24f,.74f}) seam(g,p,flip,{aft+.22f*(shoulder-aft),v},{shoulder,v},.011f,Dark,.01f);
        for (int i=1;i<=3;++i) {
            const float x=lerp(aft,shoulder,.25f*i);
            seam(g,p,flip,{x,.1f},{x,.91f},.009f,Carbon,.01f);
        }
    }
    if (!detail) {
        // A dark rear bulkhead and a floor fitted to the chin behind the glazing.
        const float wall=door-.05f;
        const Ring r=ring(wall);
        for (float s : {-1.f,1.f}) for (int i=0;i<24;++i) {
            V3 b=shape(wall,i/24.f),d=shape(wall,(i+1.f)/24);
            b.y*=s; d.y*=s;
            if (s<0) std::swap(b,d);
            g.tri({wall,0,r.mid},d,b,Carbon);
        }
        skin(g,Seal,15,1,[&](float u,float v) {
            const float x=lerp(wall,eye+.74f*bow,u);
            const Ring sectionAt=ring(x);
            const float z=std::max(sectionAt.low+.066f,f.eye.z-1.047f);
            const float reach=.97f*flank(sectionAt,z);
            return V3{x,(2*v-1)*reach,z};
        });
        crew();
    }
    chin();
}

void HelicopterBuilder::crew() {
    Geo seat=g.local(f.eye);
    const Mat fabric=rescue ? Mat{0xd04b23,.77f} : sport ? Mat{0x293549,.73f} : Mat{0x495447,.8f};
    const Mat harness{0xb7ab86,.75f};
    chair(seat.local(V3{.045f,0,-.71f}),.49f,Carbon,Ink,0);
    if (f.eye.y<0) chair(seat.local(V3{.045f,-2*f.eye.y,-.71f}),.49f,Carbon,Ink,0);
    seat.ellipsoid({-.066f,0,-.412f},{.167f,.218f,.294f},fabric,14,7);
    seat.tube({-.07f,0,-.26f},{-.075f,0,-.052f},.099f,Seal,10);
    for (float s : {-1.f,1.f}) {
        const V3 shoulder{-.069f,s*.19f,-.258f},elbow{.074f,s*.207f,-.485f};
        const V3 grip=s>0 ? V3{.357f,.041f,-.407f} : V3{.23f,-.235f,-.604f};
        seat.ellipsoid(shoulder,{.101f,.088f,.091f},fabric,9,5);
        seat.cone(shoulder,elbow,.088f,.066f,fabric,9);
        seat.cone(elbow,grip,.063f,.043f,fabric,9);
        seat.ellipsoid(grip,{.062f,.052f,.061f},Seal,9,5);
        const V3 stick=s>0 ? V3{.37f,0,-.95f} : V3{-.18f,-.232f,-.725f};
        seat.tube(stick,grip,.019f,Dark,8);
        seat.tube(lerp(stick,grip,.8f),grip+Up*.06f,.027f,Seal,8);
        seat.beam({-.21f,s*.132f,-.217f},{-.04f,s*.11f,-.15f},.058f,.028f,harness);
        seat.beam({-.04f,s*.11f,-.15f},{.095f,s*.068f,-.51f},.053f,.033f,harness);
        const V3 knee{.377f,.143f*s,-.61f},boot{.48f,.144f*s,-.973f};
        seat.cone({.01f,s*.12f,-.617f},knee,.103f,.078f,fabric,10);
        seat.cone(knee,boot,.08f,.052f,fabric,9);
        seat.ellipsoid(boot,{.149f,.072f,.062f},Seal,10,5);
        seat.beam({-.21f,s*.19f,-.32f},{-.184f,s*.18f,-.68f},.045f,.047f,Nickel);
    }
    Geo head=seat.local(V3{-.077f,0,0});
    head.ellipsoid({},{.15f,.139f,.159f},rescue ? Signal : China,18,10);
    head.ellipsoid({.055f,0,.008f},{.124f,.148f,.093f},Seal,16,8);
    head.ellipsoid({.066f,0,.011f},{.122f,.148f,.078f},glass(0x253953,.72f),16,8);
    head.ellipsoid({.081f,0,-.089f},{.081f,.079f,.064f},Carbon,10,6);
    for (float s : {-1.f,1.f}) head.tube({0,s*.127f,-.029f},{0,s*.159f,-.029f},.062f,Dark,12);
    head.tube({.02f,-.153f,-.02f},{.153f,-.081f,-.093f},.009f,Seal,6);
    head.ellipsoid({.153f,-.071f,-.09f},{.023f,.029f,.019f},Seal,8,4);
    // Binnacle, glare screen, radio stack and two MFDs visible through the quarter lights.
    seat.box({.553f,0,-.476f},{.24f,.436f,.389f},Carbon);
    seat.box({.508f,0,-.268f},{.353f,.479f,.045f},Seal);
    for (float s : {-1.f,1.f}) {
        seat.box({.429f,.104f*s,-.401f},{.02f,.186f,.166f},Seal);
        seat.box({.415f,.104f*s,-.401f},{.01f,.154f,.137f},lit(0x488c91,.48f));
        for (int i=0;i<5;++i) seat.tube({.435f,.103f*s,-.524f-.021f*i},{.41f,.103f*s,-.524f-.021f*i},.009f,Nickel,6);
    }
}

void HelicopterBuilder::chin() {
    const float r=clamp(width*.113f,.08f,.185f);
    Geo nose=g.local(f.lamp);
    nose.ellipsoid({-2*r,0,.25f*r},{3*r,1.57f*r,1.39f*r},belly,steps(16,10,6),steps(8,5,3));
    nose.tube({-.6f*r,0,0},{1.03f*r,0,0},r,Dark,steps(18,10,6));
    nose.tube({1.03f*r,0,0},{1.12f*r,0,0},.81f*r,lit(0xfff3d8,1.9f),steps(16,10,6));
    for (float s : {-1.f,1.f}) {
        V3 tip=f.tip;
        tip.y*=s;
        g.ellipsoid(tip,{.096f,.052f,.052f},lit(s>0 ? 0x36e3a2 : 0xf42d1a,2.2f),steps(10,7,5),steps(5,3,2));
        // Short paired cannon fairings nest either side of the landing lamp.
        Geo gun=g.local(f.gun(s)-V3{.327f,0,0});
        gun.ellipsoid({-.278f,0,0},{.423f,.93f*r,.83f*r},Carbon,steps(14,8,5),steps(7,4,3));
        gun.tube({-.21f,0,0},{.297f,0,0},.043f,Dark,steps(12,8,5));
        if (!detail) {
            gun.tube({.251f,0,0},{.324f,0,0},.054f,Hot,12);
            gun.tube({.324f,0,0},{.327f,0,0},.035f,Seal,12);
            for (int k=0;k<4;++k) gun.tube({.07f+.043f*k,0,0},{.083f+.043f*k,0,0},.048f,Alloy,10,false);
        }
    }
    g.ellipsoid(f.tail,{.083f,.063f,.063f},lit(0xff3824,1.7f),steps(10,7,5),steps(5,3,2));
}

// Model every blade in its hub's frame. The host turns only the grips, pitch horns and blades.
// Moving from root to tip the airfoil loses pitch, sweeps aft and bends up under load.
void HelicopterBuilder::rotorHead(V3 hub,V3 axis,float radius,int blades,float turn,float chord,float phase) {
    const bool main=axis.z!=0;
    const float direction=turn<0 ? -1.f : 1.f;
    const float boss=radius*(main ? .047f : .168f);
    const V3 x=axis.x ? Starboard : Forward,y=cross(axis,x);
    Geo fixed=g.local(Frame{hub,x,y,axis});
    const int count=steps(22,12,6);
    fixed.tube(-Up*(boss*.47f),Up*(boss*.27f),boss,Dark,count);
    fixed.cone(Up*(boss*.25f),Up*(boss*.43f),boss*1.04f,boss*.82f,Nickel,count);
    fixed.ellipsoid(Up*(boss*.41f),{.85f*boss,.85f*boss,.32f*boss},sport ? paint : Carbon,count,steps(6,4,3));
    if (!detail) {
        for (int i=0;i<blades*2;++i) {
            const V3 bolt{dir(i*Pi/blades)*(.89f*boss),.34f*boss};
            fixed.tube(bolt,bolt+Up*(.09f*boss),.055f*boss,Pale,6);
        }
    }
    auto& rotating=out.props.emplace_back(Aircraft::Prop{hub,turn,{},false,axis});
    rotating.radius=radius;
    rotating.blades=blades;
    rotating.tip=(rescue || heavy ? Signal : trim).color;
    rotating.phase=phase;
    Geo rotor{rotating.mesh,Frame{{},x,y,axis}};
    const float start=main ? .132f : .22f;
    for (int i=0;i<blades;++i) {
        Geo blade=rotor.local({},phase+Tau*i/blades);
        const float root=start*radius;
        blade.cone(Starboard*(boss*.78f),Starboard*(root+.024f),.31f*boss,.155f*chord,Alloy,steps(10,6,4),false);
        if (!detail && main) {
            const V3 pin=Starboard*(1.61f*boss);
            blade.beam(Starboard*boss,Starboard*(root+.031f),.49f*chord,.264f*chord,Dark);
            blade.tube(pin-Up*(.23f*chord),pin+Up*(.23f*chord),.151f*chord,Nickel,10);
            blade.tube(pin+Up*(.23f*chord),pin+Up*(.31f*chord),.088f*chord,Hot,6);
            blade.tube(pin, pin+Forward*(direction*chord*.46f),.061f*chord,Alloy,7);
            blade.tube(pin+Forward*(direction*chord*.46f),Starboard*(.68f*boss)-Up*(.91f*boss),.039f*chord,Nickel,6);
            blade.tube(Starboard*(root-.19f*chord),Starboard*root,.196f*chord,Hot,10,false);
        }
        const auto bladeSkin=[&](float u,float v,float side) {
            const float sweep=smooth(sport ? .83f : .91f,1,u);
            const float c=chord*(.61f+.39f*smooth(start,start+.064f,u))*(1-(sport ? .38f : .14f)*sweep);
            const float pitch=(main ? .16f-.11f*u : .39f-.31f*u)*direction;
            const float across=c*(.5f-v);
            const float depth=(main ? .057f : .088f)*c*std::sin(Pi*v);
            const float tip=sweep*chord*(sport ? .84f : .25f);
            return V3{across-direction*tip,radius*u,across*pitch+side*depth+(main ? radius*.012f*u*u : 0.f)};
        };
        const Mat top{0x343c45,.37f,.32f};
        wing(blade,bladeSkin,steps(main ? 12 : 6,4,2),steps(5,3,2),top,Carbon,start,.916f);
        if (detail<2) {
            wing(blade,bladeSkin,1,3,China,China,.916f,.934f);
            wing(blade,bladeSkin,1,3,Carbon,Carbon,.934f,.952f);
        }
        const Mat flash=rescue || heavy ? Signal : trim;
        wing(blade,bladeSkin,steps(3,2,1),steps(4,3,2),flash,flash,detail<2 ? .952f : .916f,1);
        if (detail==0 && main) {
            wingtip(blade,bladeSkin,1,Starboard*(.015f*chord),5,flash);
            // Erosion shield along the leading edge.
            for (float side : {-1.f,1.f}) skin(blade,Alloy,16,1,[&](float u,float v) {
                return bladeSkin(lerp(start+.052f,.916f,u),direction>0 ? .05f*v : 1-.05f*v,side)+Up*(side*.004f);
            },side*direction<0);
        }
    }
}

void HelicopterBuilder::mainRotor(float x,float roof,float height,int blades,float chord,float turn,float phase) {
    const V3 hub{x,0,height};
    const float d=height-roof,b=.047f*a.halfSpan;
    Geo mast=g.local(hub);
    const int n=steps(22,12,7);
    // On a coaxial mast the upper bearing sits on the lower head's centre shaft.
    if (roof<0) {
        mast.tube(Up*roof,{},.36f*b,Nickel,n);
    } else {
        mast.cone(Up*(-d-.08f),-Up*(.47f*d),1.84f*b,.91f*b,paint,n);
        mast.cone(-Up*(.47f*d),-Up*(.4f*d),.94f*b,.81f*b,Dark,n);
        mast.tube(-Up*d,{},.41f*b,Pale,n);
        if (!detail) {
            for (int i=0;i<6;++i) {
                const V3 arm{dir(Tau*i/6),0};
                mast.tube(arm*(1.66f*b)-Up*d,arm*(.78f*b)-Up*(.53f*d),.087f*b,Dark,7);
                mast.tube(arm*(.78f*b)-Up*(.53f*d),arm*(.65f*b)-Up*(.86f*b),.048f*b,Nickel,6);
            }
        }
    }
    mast.tube(-Up*(.98f*b),-Up*(.81f*b),.79f*b,Alloy,n);
    mast.tube(-Up*(.8f*b),-Up*(.72f*b),.68f*b,Carbon,n);
    rotorHead(hub,Up,a.halfSpan,blades,turn,chord,phase+.29f);
}

// A shaft engine has a screened inlet, a long reduction case and an open, heat-stained exhaust.
void HelicopterBuilder::turbine(V3 inlet,float length,float radius) {
    const float r=radius,L=length;
    Geo pod=g.local(inlet);
    const int n=steps(26,14,8);
    const auto wall=[&](float t) {
        return r*section(t,{{0,.78f},{.065f,.92f},{.27f,1},{.57f,.96f},{.83f,.77f},{1,.61f}});
    };
    const auto run=[&](float from,float to,Mat m,float lift,int segments) {
        lathe(pod,m,segments,n,[&](float u) {
            const float t=lerp(from,to,u);
            return V2{-L*t,wall(t)+lift};
        },true);
    };
    run(0,1,paint,0,steps(18,8,4));
    run(0,.048f,trim,.007f,2);
    pod.tube({-.032f*L,0,0},{.002f,0,0},r*.776f,Seal,n);
    pod.cone({-L,0,0},{-1.133f*L,0,.16f*r},r*.62f,r*.515f,Hot,n,false);
    pod.cone({-L*1.134f,0,.16f*r},{-1.138f*L,0,.16f*r},r*.516f,r*.46f,Nickel,n,false);
    pod.tube({-1.13f*L,0,.16f*r},{-1.135f*L,0,.16f*r},r*.462f,Seal,n);
    if (detail==2) return;
    pod.torus({.003f,0,0},Forward,.73f*r,.066f*r,Nickel,n,6);
    for (int i=-4;i<=4;++i) {
        const float h=.14f*i,b=std::sqrt(.68f*.68f-h*h);
        pod.beam({.013f,-b*r,r*h},{.013f,b*r,r*h},.048f*r,.045f*r,Alloy);
    }
    pod.tube({.011f,0,-.685f*r},{.017f,0,.685f*r},.044f*r,Dark,6);
    run(.81f,.856f,belly,.009f,2);
    if (detail) return;
    for (float t : {.071f,.245f,.623f,.804f,.976f}) run(t,t+.006f,Carbon,.006f,1);
    for (int i=0;i<8;++i) {
        const float angle=Tau*i/8;
        const V3 radial{0,std::sin(angle),std::cos(angle)};
        const V3 lug=radial*(wall(.255f)+.007f)-Forward*(.255f*L);
        pod.tube(lug,lug+radial*.011f,r*.046f,Nickel,6);
    }
    for (float side : {-1.f,1.f}) for (int i=0;i<6;++i) {
        const float t=.36f+i*.037f;
        skin(pod,Dark,1,6,[&](float u,float v) {
            const float q=t+.021f*u,angle=side*(.42f+.87f*v),b=wall(q)+.006f+.04f*r*u;
            return V3{-L*q,b*std::sin(angle),b*std::cos(angle)};
        },side>0);
    }
    pod.torus({-1.096f*L,0,.11f*r},Forward,.55f*r,.036f*r,Alloy,n,5);
}

void HelicopterBuilder::boom(V3 root,V3 end,float rootRadius,float endRadius) {
    const auto path=[&](float t){return lerp(root,end,t);};
    const auto radius=[&](float t){return lerp(rootRadius,endRadius,t*(1.39f-.39f*t));};
    const V3 axis=unit(end-root),across=cross(Up,axis),rise=unit(cross(axis,across));
    const auto hull=[&](float u,float v) {
        const V2 d=dir(Tau*v);
        return path(u)+radius(u)*(unit(across)*d.x+rise*(1.11f*d.y));
    };
    const int n=steps(32,14,8);
    skin(g,paint,steps(18,7,3),n,hull,true);
    g.ellipsoid(end,{endRadius,endRadius,1.11f*endRadius},paint,n,steps(9,5,3));
    for (float edge : {0.f,.5f}) {
        const auto stripe=[&](float u,float v) {
            const float a0=.014f+u*.023f;
            const float t=edge+(edge==0 ? 1 : -1)*(a0+v*(.027f+.048f*u));
            const V3 q=hull(u,t);
            return q+unit(q-path(u))*(detail ? .021f : .009f);
        };
        skin(g,trim,steps(16,8,4),steps(5,3,2),stripe,edge==0);
    }
    if (detail==2) return;
    // Guard over the tail drive, individual joining bands and service access.
    hose(g,belly,steps(12,6,3),steps(10,6,4),[&](float t) {
        return path(t)+rise*(1.057f*radius(t));
    },[&](float t) {return V2{.245f,.192f}*radius(t);});
    for (float t : {.69f,.75f,.81f}) overlay(g,t==.75f ? Carbon : trim,hull,true,{t,0},{t+.037f,1},1,n,.014f);
    if (detail) return;
    for (int k=1;k<7;++k) {
        const float t=k/7.f;
        seam(g,hull,true,{t,0},{t,1},.009f,Dark,.008f);
        rivets(g,hull,true,{t+.006f,0},{t+.006f,1},14,.009f,Nickel,.011f);
    }
    for (float edge : {.5f,1.f}) {
        const bool starboard=edge==.5f;
        const float dirSign=starboard ? 1.f : -1.f;
        const int number=skyport::planeIndex(craft);
        const char mark[]{'T','R','P','-',char('0'+number/10),char('0'+number%10),char('A'+livery)};
        script(g,hull,true,{.43f,edge-dirSign*.04f},{-dirSign*.032f,0},{0,-dirSign*.089f},
               {mark,sizeof(mark)},livery==2 || paint.color==0xe3e6de ? Dark : China,6,.02f);
    }
}

void HelicopterBuilder::stabilizer(float x,float z,float chord,bool endplates) {
    for (float s : {-1.f,1.f}) {
        const V3 tip{f.tip.x,s*f.tip.y,f.tip.z};
        const V3 root{x,0,z};
        Fin surface{root+Forward*(.52f*chord),tip+Forward*(.25f*chord),chord,.5f*chord,.136f*chord,.067f*chord};
        fin(g,surface,detail,paint,paint);
        if (detail<2) {
            for (float face : {-1.f,1.f}) {
                const auto p=[&](float u,float v){return surface(u,v,face);};
                overlay(g,trim,p,face<0,{.846f,.03f},{.936f,1},2,steps(12,6,3),.009f);
                seam(g,p,face<0,{.12f,.828f},{.82f,.828f},.016f,Carbon,.012f);
            }
        }
        if (!endplates) continue;
        const V3 upper{f.tail.x,s*f.tail.y,f.tail.z};
        const V3 lower=tip-Up*(.31f*chord)+Forward*(.06f*chord);
        Fin rudder{lower+Forward*(chord*.41f),upper+Forward*(chord*.18f),.82f*chord,.36f*chord,.12f*chord,.048f*chord};
        fin(g,rudder,detail,paint,paint);
        if (detail<2) for (float face : {-1.f,1.f}) {
            const auto p=[&](float u,float v){return rudder(u,v,face);};
            overlay(g,trim,p,face<0,{.71f,.04f},{.91f,1},2,steps(10,5,2),.008f);
            seam(g,p,face<0,{.07f,.77f},{.93f,.8f},.016f,Dark,.013f);
        }
    }
}

void HelicopterBuilder::tailRotor(float x,float z,float r,int count,bool duct) {
    const V3 center{x,0,z};
    const int n=steps(44,24,12);
    V3 hub=center;
    if (duct) {
        // A flared annulus leaves the fan open all the way through the vertical stabilizer.
        Geo cowl=g.local(Frame{center,Starboard,-Forward,Up});
        const float depth=.265f*r;
        lathe(cowl,paint,steps(12,6,3),n,[&](float t) {
            const V2 d=dir(Pi*(1-t));
            return V2{depth*d.x,r*(1.087f+.27f*d.y)};
        });
        lathe(cowl,Carbon,steps(8,4,2),n,[&](float t) {
            return V2{depth*(2*t-1),r*(1.042f+.045f*std::pow(2*t-1,4.f))};
        },true);
        for (float s : {-1.f,1.f}) {
            cowl.torus({s*depth,0,0},Forward,1.087f*r,.037f*r,trim,n,steps(7,4,3));
            if (!detail) for (int i=0;i<20;++i) {
                const V2 a0=dir(Tau*i/20)*(1.195f*r);
                const V3 pin{s*depth*.91f,a0.x,a0.y};
                cowl.tube(pin,pin+Forward*(s*.018f),.017f*r,Alloy,6);
            }
        }
        for (int i=0;i<4;++i) {
            const V2 a0=dir(i*Pi*.5f+.27f)*r;
            cowl.beam({-.14f*r,0,0},{-.14f*r,1.079f*a0.x,1.079f*a0.y},.064f*r,.08f*r,Alloy);
        }
        cowl.tube({-.19f*r,0,0},{.115f*r,0,0},.186f*r,Carbon,steps(18,10,6));
        hub.y=.109f*r;
        fin(g,{center+V3{.99f*r,0,1.057f*r},f.tail+Forward*(.37f*r),1.79f*r,.74f*r,.31f*r,.1f*r},detail,paint,paint);
        fin(g,{center+V3{.67f*r,0,-1.35f*r},center+V3{.87f*r,0,-1.05f*r},r,1.43f*r,.105f*r,.21f*r},detail,belly,belly);
    } else {
        hub.y=.34f*r;
        const V3 root=center+V3{.76f*r,0,-.67f*r};
        const Fin blade{root,f.tail+Forward*(.24f*r),1.17f*r,.5f*r,.21f*r,.081f*r};
        fin(g,blade,detail,paint,paint);
        if (detail<2) for (float side : {-1.f,1.f}) {
            const auto p=[&](float u,float v){return blade(u,v,side);};
            overlay(g,trim,p,side<0,{.717f,.02f},{.893f,1},2,9,.009f);
        }
        g.cone(center-Starboard*(.139f*r),hub,.19f*r,.126f*r,Dark,steps(16,10,6));
        g.ellipsoid(center-Starboard*(.125f*r),{.215f*r,.143f*r,.211f*r},paint,steps(14,9,6),steps(8,5,3));
        if (detail<2) {
            const V3 guard{x-.39f*r,0,std::max(.22f,z-1.17f*r)};
            g.tube(root-Forward*(.18f*r)+Up*(.08f*r),guard,.025f*r,Carbon,6);
            g.tube(center-Forward*(.28f*r),guard,.024f*r,Alloy,6);
        }
    }
    rotorHead(hub,Starboard,r,count,duct ? -6.f : -4.f,(duct ? .224f : .158f)*r,.39f);
}

void HelicopterBuilder::skids() {
    const float r=f.mainRadius;
    for (float s : {-1.f,1.f}) {
        const float y=s*f.main.y;
        const V3 front{f.nose.x+.36f,y,r},back{f.main.x-.57f,y,r};
        const Mat rail=sport ? trim : Dark;
        g.tube(back,front,r,rail,steps(12,8,5));
        const auto tip=[&](float t){return front+V3{.49f*t,-s*.079f*t*t,.199f*t*t};};
        hose(g,rail,steps(8,4,2),steps(12,8,5),tip,[&](float t){return V2{r,r}*(1-.27f*t);});
        g.ellipsoid(tip(1),{r*.76f,r*.76f,r*.76f},Nickel,8,4);
        for (V3 pivot : {f.main,f.nose}) {
            const V3 anchor{pivot.x,s*width*.43f,pivot.z},foot{pivot.x-.122f,y,r};
            const V3 elbow=lerp(anchor,foot,.62f)+V3{0,s*.052f,.06f};
            g.tube(anchor,elbow,r*.924f,belly,steps(10,6,4));
            g.tube(elbow,foot,r*.924f,belly,steps(10,6,4));
            g.ellipsoid(elbow,{r,r,r},belly,steps(8,6,4),steps(5,3,2));
            if (detail) continue;
            g.tube(foot-Forward*.084f+Up*.016f,foot+Forward*.084f+Up*.016f,r*1.21f,Alloy,10);
            g.tube(lerp(foot,elbow,.17f),lerp(foot,elbow,.25f),r*1.02f,trim,10);
            g.tube(elbow,elbow+Starboard*(s*.19f),.027f,Nickel,7);
        }
        if (detail<2) {
            const float z=.24f*(f.main.z+f.nose.z);
            const V3 step{.5f*(f.main.x+f.nose.x),y+s*.094f,z};
            g.box(step,{f.nose.x-f.main.x+.19f,.138f,.043f},Dark);
            g.box(step+Up*.023f,{f.nose.x-f.main.x+.13f,.121f,.017f},rubber());
            for (float x : {f.main.x,f.nose.x}) g.beam({x,y*.817f,z},{x,step.y,z},.054f,.04f,Alloy);
        }
    }
}

void HelicopterBuilder::floats() {
    for (float s : {-1.f,1.f}) {
        const float y=s*f.main.y;
        Geo pontoon=g.local(V3{0,y,.226f});
        const auto shell=[&](float u,float v) {
            const V2 d=dir(Tau*v);
            const float bow=smooth(.76f,1,u),stern=smooth(.22f,0,u);
            const float radius=.226f*(1-.965f*bow-.57f*stern);
            return V3{lerp(-2.17f,2.8f,u),1.18f*d.x*radius,d.y*radius+.18f*bow+.076f*stern};
        };
        skin(pontoon,belly,steps(32,15,7),steps(20,10,6),shell,true);
        for (float t : {.09f,.27f,.48f,.68f,.867f}) {
            overlay(pontoon,t<.2f || t>.8f ? trim : Dark,shell,true,{t,0},{t+.025f,1},2,steps(20,10,6),.008f);
        }
        pontoon.tube({-2.169f,0,.076f},{-2.19f,0,.076f},.099f,Dark,12);
        for (V3 pivot : {f.main,f.nose}) {
            const V3 foot{pivot.x,y,.413f};
            faired(g,foot,{pivot.x,s*.34f,pivot.z},.21f,.115f,paint,steps(14,8,5));
            g.tube(foot,{pivot.x-.49f,s*.32f,pivot.z},.036f,Alloy,steps(10,6,4));
            g.beam(foot-Forward*.16f,foot+Forward*.16f,.24f,.086f,Dark);
            g.tube(foot,{foot.x,0,foot.z},.048f,Dark,8);
        }
        g.box({.28f,y,.473f},{2.86f,.2f,.057f},Carbon);
        if (!detail) for (int i=0;i<24;++i)
            g.box({-1.04f+i*.115f,y,.503f},{.025f,.18f,.011f},Alloy);
    }
}

void HelicopterBuilder::wheels() {
    for (bool front : {false,true}) {
        const V3 mount=front ? f.nose : f.main;
        const float r=front ? f.noseRadius : f.mainRadius;
        const bool pair=heavy || (front && rescue);
        for (float s : {-1.f,1.f}) {
            if (s<0 && mount.y==0) continue;
            const float offset=mount.y==0 ? 0.f : s;
            const V3 anchor{mount.x,s*std::min(.69f*width,mount.y),mount.z};
            const V3 axle{mount.x-.23f*r,s*mount.y,r};
            const V3 leg=axle-Starboard*(pair ? 0 : .48f*r*offset);
            const V3 joint=lerp(anchor,leg,.533f)+Forward*(.345f*r);
            const int n=steps(12,8,5);
            g.tube(anchor,joint,.282f*r,belly,n);
            g.tube(joint,leg,.187f*r,Nickel,n);
            g.tube(leg,lerp(leg,joint,.32f),.219f*r,Dark,n);
            g.tube(axle-Starboard*(.595f*r),axle+Starboard*(.595f*r),.192f*r,Alloy,n);
            const float w=pair ? .53f*r : .63f*r;
            for (float side : {-1.f,1.f}) {
                if (!pair && side<0) continue;
                const V3 wheelAt=axle+Starboard*(pair ? side*.34f*r : 0.f);
                tire(g,wheelAt,r,w,detail);
                if (detail) continue;
                const V3 outboard=Starboard*(pair ? side : offset);
                const V3 disc=wheelAt+outboard*(w*.44f);
                g.tube(disc,disc+outboard*(.067f*r),.345f*r,Dark,12);
                g.tube(disc,disc+outboard*(.087f*r),.201f*r,Alloy,10);
                for (int i=0;i<6;++i) {
                    const V2 p=dir(Tau*i/6)*(.267f*r);
                    const V3 bolt=disc+V3{p.x,0,p.y};
                    g.tube(bolt,bolt+outboard*(.084f*r),.036f*r,Nickel,5);
                }
            }
            if (detail==2) continue;
            const V3 link=joint-Forward*(.66f*r);
            g.beam(lerp(anchor,joint,.68f),link,.118f*r,.149f*r,Alloy);
            g.beam(lerp(joint,leg,.65f),link,.119f*r,.147f*r,Dark);
            g.tube(anchor+Forward*(mount.z*.43f),joint,.102f*r,Alloy,7);
            if (!detail) {
                const V3 hoseOff=Starboard*(s*.224f*r);
                g.tube(anchor+hoseOff,link+hoseOff,.039f*r,Seal,5);
                g.tube(link+hoseOff,leg+hoseOff,.039f*r,Seal,5);
            }
        }
    }
}

void HelicopterBuilder::sideTank(V3 center,V3 size,Mat shell) {
    const auto surface=[&](float u,float v) {
        const float q=2*u-1;
        const float t=std::sqrt(sat(1-q*q*q*q));
        const V2 d=dir(Tau*v);
        return center+V3{size.x*q,size.y*d.x*t,size.z*d.y*t};
    };
    skin(g,shell,steps(26,13,7),steps(18,10,6),surface,true);
    if (detail==2) return;
    for (float q : {.24f,.76f})
        overlay(g,Dark,surface,true,{q,0},{q+.021f,1},1,steps(18,10,6),.008f);
    if (!detail) {
        overlay(g,trim,surface,true,{.099f,0},{.14f,1},2,18,.009f);
        g.tube(center+Up*(.992f*size.z),center+Up*(size.z+.031f),.076f,Alloy,12);
    }
}

void HelicopterBuilder::hoist(float x,float z) {
    // Starboard winch with a cable guide and a latched hook. A folded litter travels to port.
    const V3 winch{x,width+.41f,z};
    for (float d : {-.21f,.21f}) {
        const V3 point=winch+Forward*d;
        g.beam({x+d,.42f*width,z-.11f},point,.097f,.106f,Dark);
        g.beam({x+d,.79f*width,z-.425f},point,.057f,.063f,Alloy);
    }
    Geo w=g.local(winch);
    w.tube({-.279f,0,0},{.279f,0,0},.147f,Carbon,steps(18,10,6));
    w.tube({-.19f,0,0},{.19f,0,0},.159f,Signal,steps(16,10,6));
    w.tube({.29f,0,-.087f},{.29f,0,-.33f},.027f,Alloy,7);
    w.torus({.29f,0,-.399f},Starboard,.068f,.022f,Signal,steps(15,9,6),5);
    if (!detail) {
        for (int i=0;i<11;++i) w.torus({-.16f+.031f*i,0,0},Forward,.16f,.012f,Nickel,14,5);
        w.box({.279f,0,-.145f},{.117f,.13f,.116f},Seal);
        w.tube({.305f,0,-.21f},{.305f,0,-.312f},.047f,Signal,8);
    }
    const float deck=f.main.z+.059f;
    Geo bed=g.local(V3{x-.368f,-width-.19f,deck});
    bed.box({},{2.023f,.397f,.119f},Signal);
    bed.box({0,0,.085f},{1.91f,.359f,.074f},Carbon);
    for (float s : {-1.f,1.f}) {
        bed.tube({-1.08f,s*.209f,.076f},{1.08f,s*.209f,.076f},.028f,Nickel,steps(9,6,4));
        bed.beam({s*.742f,.77f,0},{s*.742f,-.21f,0},.096f,.096f,Dark);
        bed.box({s*.51f,0,.126f},{.092f,.395f,.027f},trim);
        g.beam({x+s*.71f,.71f*width,deck-.18f},{x+s*.71f,width+.23f,deck-.18f},.084f,.064f,Alloy);
    }
    g.box({x,width+.22f,deck-.18f},{1.69f,.179f,.057f},Dark);
    g.box({x,width+.31f,deck-.18f},{1.57f,.02f,.039f},Signal);
    // Gimballed searchlight and forward-looking camera share a belly mount.
    Geo light=g.local(V3{a.nose-.67f,0,f.lamp.z-.322f});
    light.tube({},Up*.48f,.112f,Dark,steps(14,9,5));
    light.ellipsoid({},{.215f,.218f,.204f},Carbon,steps(18,10,6),steps(10,5,3));
    for (float s : {-1.f,1.f}) {
        const V3 p{.163f,.083f*s,-.032f};
        light.tube(p-Forward*.096f,p+Forward*.041f,.084f,Nickel,steps(12,8,5));
        light.tube(p+Forward*.041f,p+Forward*.05f,.069f,s>0 ? glass(0x325064) : lit(0xffeac7,1.4f),steps(12,8,5));
    }
}

void HelicopterBuilder::compound(float x,float z,float radius) {
    // The push propeller sits behind the empennage, clear of both rudders.
    const V3 hub{x,0,z};
    g.cone(hub+Forward*(radius*.66f),hub,.32f*radius,.165f*radius,Dark,steps(18,10,6));
    g.cone(hub-Forward*(radius*.037f),hub-Forward*(radius*.258f),.16f*radius,.028f*radius,paint,steps(18,10,6));
    rotorHead(hub,Forward,radius,6,-3,.192f*radius,.18f);
}

void HelicopterBuilder::tandem(float front,float rear,float roof,int blades) {
    const bool freight=craft==Craft::Crossbill;
    const float backHead=a.height-.35f,frontHead=backHead-(freight ? 1.04f : .86f);
    // Forward and aft rotors overlap in plan. Their heads sit on different decks.
    for (bool back : {true,false}) {
        const float x=back ? rear : front,h=back ? backHead : frontHead;
        const float low=roof-(back ? 1.1f : .35f),high=h-.66f;
        const float scale=back ? 1.f : .78f;
        const auto tower=[&](float u,float v) {
            V2 d=dir(Tau*v);
            const float chord=scale*lerp(2.23f,.86f,u);
            return V3{x+chord*d.x+(back ? 1 : -1)*.73f*(1-u),scale*(1.07f-.39f*u)*d.y,lerp(low,high,u)};
        };
        skin(g,paint,steps(9,5,3),steps(28,14,8),tower,true);
        g.ellipsoid({x,0,high},{.87f*scale,.694f*scale,.201f},belly,steps(24,12,6),steps(8,5,3));
        if (detail<2) {
            overlay(g,trim,tower,true,{.67f,0},{.83f,1},2,steps(28,14,8),.014f);
            for (float t : {.25f,.75f}) {
                overlay(g,Dark,tower,true,{.29f,t-.088f},{.56f,t+.088f},2,8,.017f);
                if (!detail) for (int i=0;i<5;++i)
                    seam(g,tower,true,{.31f+i*.054f,t-.08f},{.31f+i*.054f,t+.08f},.022f,Alloy,.032f);
            }
        }
        mainRotor(x,high,h,blades,freight ? .439f : .603f,back ? -1.f : 1.f,back ? Pi/blades : 0);
    }
    for (float s : {-1.f,1.f}) {
        const V3 intake{rear+1.82f,s*(width+.31f),roof+.057f};
        g.beam({rear+.42f,0,roof-.31f},intake-Forward*1.19f,.65f,.39f,belly);
        turbine(intake,2.96f,.504f);
        sideTank({-.36f,s*(f.tip.y-.16f),f.tip.z},{5.18f,.417f,.487f},belly);
    }
}

void HelicopterBuilder::truss() {
    // Bell 47: the drive shaft runs along the ridge of a triangular Warren truss.
    const auto corner=[](float t,int rail) {
        const float x=lerp(-.287f,-8.04f,t),w=lerp(.485f,.036f,t);
        return V3{x,rail*w,lerp(1.28f,1.59f,t)+(rail ? -.71f : 1.1f)*w};
    };
    for (int rail=-1;rail<=1;++rail) {
        g.tube(corner(0,rail),corner(1,rail),.038f,paint,steps(9,6,4));
        const int next=rail==1 ? -1 : rail+1;
        const int bays=steps(13,10,6);
        for (int i=0;i<bays;++i) {
            const float q=float(i)/bays,t=(i+1.f)/bays;
            const V3 b=corner(q,i%2 ? rail : next),d=corner(t,i%2 ? next : rail);
            g.tube(b,d,.022f,paint,steps(6,4,3),false);
            if (!detail) {
                g.tube(corner(q,rail),corner(q,next),.018f,Dark,5,false);
                g.ellipsoid(b,{.047f,.047f,.047f},Alloy,7,4);
            }
        }
    }
    g.tube(corner(0,0)+Up*.067f,corner(1,0)+Up*.067f,.026f,Alloy,8);
    g.tube({0,0,.78f},{0,0,2.28f},.188f,Dark,steps(14,9,5));
    g.box({-.21f,0,1.215f},{.697f,.546f,.757f},Hot);
    for (float s : {-1.f,1.f}) {
        sideTank({-.19f,s*.63f,1.83f},{.58f,.232f,.226f},paint);
        g.tube({-.96f,0,1.47f},{.09f,s*.54f,.66f},.053f,paint,8);
        g.tube({-.48f,s*.52f,.96f},{.34f,s*.53f,1.78f},.046f,Alloy,8);
        for (int i=0;i<3;++i) {
            const V3 p{-.445f+.209f*i,s*.218f,1.27f};
            g.tube(p,p+Starboard*(s*.309f),.093f,Alloy,9);
            g.tube(p+Starboard*(s*.295f),{-.74f,s*.418f,.81f},.034f,Hot,6);
            if (!detail) for (int j=0;j<6;++j) {
                V3 b=p+Starboard*(s*(.068f+.035f*j));
                g.tube(b,b+Starboard*(s*.015f),.111f,Dark,8);
            }
        }
        g.tube({-.74f,s*.418f,.81f},{-1.06f,s*.385f,.67f},.072f,Hot,9);
    }
    g.torus({-8.04f,0,1.61f},Starboard,1.054f,.024f,paint,steps(42,24,14),5);
}

void HelicopterBuilder::crane() {
    // Open belly under a high, narrow spine, with splayed landing legs outside the load.
    const bool sky=craft==Craft::Skycrane;
    const float z=sky ? 3.56f : 3.46f;
    const float rear=sky ? -5.84f : -6.48f;
    const auto spine=loft([&](float x) {
        const float t=smooth(rear,1,x);
        return Ring{.58f+t*.399f,z+.331f+.22f*t,z,z-.39f-.186f*t,3.72f};
    });
    for (float s : {-1.f,1.f}) {
        const auto p=[&](float u,float v) {V3 q=spine(lerp(rear,4.42f,u),v); q.y*=s;return q;};
        skin(g,paint,steps(18,9,5),steps(20,9,5),p,s<0);
        overlay(g,trim,p,s<0,{0,.52f},{1,.649f},6,2,.017f);
        if (!detail) for (int i=1;i<12;++i) {
            const float t=i/12.f;
            seam(g,p,s<0,{t,.08f},{t,.89f},.013f,Dark,.012f);
            rivets(g,p,s<0,{t+.004f,.134f},{t+.004f,.88f},11,.016f,Nickel,.012f);
        }
        const V3 shoe{f.main.x,s*f.main.y,f.mainRadius+.24f};
        const V3 hip{f.main.x,s*.47f,z};
        g.beam(hip,shoe,.233f,.264f,paint);
        g.tube(hip+Forward*1.93f,shoe,.086f,Alloy,steps(10,7,4));
        g.tube(hip-Forward*1.194f,shoe,.074f,Dark,steps(10,7,4));
        if (sky) {
            const V3 mount{4.11f,s*1.31f,3.07f};
            g.beam(mount,mount-Starboard*(s*.68f),.557f,.35f,belly);
            g.tube({-1.91f,s*.467f,3.22f},{-.61f,0,1.38f},.022f,Alloy,6);
            g.tube({.88f,s*.467f,3.22f},{-.61f,0,1.38f},.022f,Alloy,6);
        }
    }
    g.ellipsoid({rear,0,z},{.74f,.58f,.374f},paint,steps(16,9,5),steps(8,5,3));
    if (sky) {
        g.tube({-.61f,0,1.43f},{-.61f,0,1.18f},.156f,Signal,10);
        g.torus({-.61f,0,1.04f},Starboard,.168f,.044f,Hot,steps(20,10,6),6);
    }
}

void HelicopterBuilder::cargo(float x,float length,float bottom,float top,float half) {
    const float height=top-bottom;
    Geo box=g.local(V3{x,0,bottom+height*.5f});
    box.box({},{length,2*half,height},belly);
    for (float s : {-1.f,1.f}) {
        const float y=s*half;
        for (float z : {-.475f*height,.475f*height}) {
            box.box({0,y,z},{length+.068f,.133f,.123f},trim);
        }
        const int ribs=steps(20,10,4);
        for (int i=0;i<ribs;++i) {
            const float dx=length*((i+.5f)/ribs-.5f);
            box.box({dx,y,0},{.09f,.082f,height*.917f},paint);
        }
        for (float end : {-1.f,1.f}) {
            const float dx=end*.5f*length;
            box.box({dx,y,0},{.148f,.162f,height},Dark);
            box.box({dx,.47f*y,0},{.081f,.872f*half,.861f*height},paint);
            if (detail<2) {
                const V3 lock{dx+.085f*end,.34f*y,0};
                box.tube(lock-Up*(height*.44f),lock+Up*(height*.44f),.034f,Nickel,8);
                box.beam(lock,lock+Starboard*(s*.24f),.036f,.058f,Dark);
                box.box({dx+.081f*end,.78f*y,.284f*height},{.035f,.274f,.139f},Signal);
            }
        }
    }
}

// The cabin dimensions set the transition into the boom, the section of the nose and the glass rake.
// Rotor stations below are blade heights, with clearance above the inlet and transmission fairings.
void HelicopterBuilder::build() {
    const auto twins=[&](V3 inlet,float length,float radius) {
        turbine(inlet,length,radius);
        turbine({inlet.x,-inlet.y,inlet.z},length,radius);
    };
    const auto coaxial=[&](float roof,float lower,float upper,int blades,float chord) {
        mainRotor(0,roof,lower,blades,chord);
        mainRotor(0,lower-upper,upper,blades,chord,-1,Pi/blades);
    };
    const auto pairs=[&](V3 center,V3 radii,Mat m) {
        sideTank(center,radii,m);
        sideTank({center.x,-center.y,center.z},radii,m);
    };
    switch (craft) {
    case Craft::Bell47:
        cabin(.047f,.69f,.873f,2.21f,.531f,2,1.269f,.419f,.02f,0);
        truss();
        stabilizer(-5.5f,1.68f,.493f);
        tailRotor(-8.04f,1.61f,.968f,2,false);
        mainRotor(0,2.108f,2.742f,2,.286f);
        skids();
        break;
    case Craft::MD500:
        cabin(-1.746f,-.213f,.754f,2.171f,.488f,2.04f,1.392f,.204f,.165f,1);
        boom({-1.18f,0,1.44f},{-6.247f,0,1.846f},.311f,.107f);
        stabilizer(-6.14f,2.558f,.651f);
        tailRotor(-6.247f,1.846f,.794f,2,false);
        turbine({-.147f,0,1.935f},1.548f,.246f);
        mainRotor(0,2.113f,2.673f,5,.188f);
        skids();
        // Exposed observation benches with outboard foot bars.
        for (float s : {-1.f,1.f}) {
            g.box({.124f,s*.936f,.937f},{1.278f,.481f,.09f},Carbon);
            for (float x : {-.352f,.591f}) {
                g.tube({x,s*.57f,.73f},{x,s*1.103f,.911f},.037f,Alloy,7);
                g.tube({x,s*1.114f,.929f},{x,s*1.214f,.536f},.029f,Dark,7);
            }
            g.tube({-.384f,s*1.214f,.536f},{.624f,s*1.214f,.536f},.034f,Dark,7);
        }
        break;
    case Craft::Bell206:
        cabin(-2.33f,-.896f,.808f,2.469f,.661f,3.08f,1.717f,.261f,.31f,2);
        boom({-1.82f,0,1.715f},{-7.886f,0,1.967f},.356f,.121f);
        stabilizer(-5.51f,1.871f,.695f);
        tailRotor(-7.886f,1.967f,.854f,2,false);
        turbine({.251f,0,2.53f},2.065f,.376f);
        mainRotor(0,2.481f,3.293f,2,.329f);
        skids();
        break;
    case Craft::Cabri:
        cabin(-1.589f,-.402f,.728f,2.003f,.422f,2.18f,1.342f,.19f,.092f,0);
        boom({-1.15f,0,1.324f},{-5.301f,0,1.468f},.231f,.115f);
        stabilizer(-4.46f,1.435f,.58f);
        tailRotor(-5.996f,1.468f,.514f,7,true);
        turbine({-.394f,0,1.827f},1.066f,.219f);
        mainRotor(0,1.956f,2.423f,3,.197f);
        skids();
        break;
    case Craft::Pika:
        cabin(-1.181f,-.167f,.559f,1.925f,.416f,2.3f,1.119f,.243f,.072f,0);
        boom({-.88f,0,1.143f},{-3.271f,0,1.371f},.241f,.133f);
        stabilizer(-3.013f,1.342f,.774f,true);
        twins({-.126f,.431f,1.426f},1.251f,.183f);
        coaxial(1.896f,2.561f,3.236f,2,.201f);
        skids();
        break;
    case Craft::Tanager:
        cabin(-2.16f,-.76f,.874f,2.566f,.859f,2.66f,1.95f,.274f,.218f,2);
        boom({-1.344f,0,1.964f},{-7.212f,0,2.193f},.374f,.134f);
        stabilizer(-5.36f,2.118f,.764f);
        tailRotor(-7.212f,2.193f,.861f,3,false);
        twins({.194f,.357f,2.463f},1.87f,.278f);
        mainRotor(0,2.449f,3.364f,4,.251f);
        floats();
        break;

    case Craft::H130:
        cabin(-2.693f,-.85f,1.078f,2.61f,.576f,2.44f,1.91f,.322f,.184f,2);
        boom({-1.89f,0,1.961f},{-7.113f,0,2.158f},.391f,.198f);
        stabilizer(-5.61f,2.116f,.943f);
        tailRotor(-8.164f,2.158f,.753f,10,true);
        turbine({.33f,0,2.652f},2.81f,.411f);
        mainRotor(0,2.668f,3.462f,3,.319f);
        skids();
        break;
    case Craft::A109:
        cabin(-2.814f,-.976f,.909f,2.277f,.497f,2.61f,1.597f,.27f,.586f,3);
        boom({-1.681f,0,1.624f},{-8.657f,0,2.219f},.391f,.169f);
        stabilizer(-6.153f,1.994f,.791f);
        tailRotor(-8.657f,2.219f,1.045f,2,false);
        twins({.651f,.378f,2.399f},2.653f,.35f);
        pairs({-1.036f,.814f,.87f},{1.164f,.318f,.281f},paint);
        mainRotor(0,2.313f,3.391f,4,.292f);
        wheels();
        break;
    case Craft::S97:
        cabin(-3.446f,-1.313f,1.044f,2.383f,.519f,2.81f,1.739f,.434f,.586f,2);
        boom({-2.316f,0,1.716f},{-6.935f,0,1.87f},.571f,.323f);
        stabilizer(-5.856f,1.853f,1.198f,true);
        compound(-7.302f,1.87f,1.193f);
        twins({.796f,.722f,2.328f},3.197f,.384f);
        pairs({-.706f,.882f,.963f},{1.87f,.369f,.318f},belly);
        coaxial(2.415f,3.481f,4.266f,4,.267f);
        wheels();
        break;
    case Craft::Katana:
        cabin(-3.051f,-.711f,.692f,1.997f,.391f,2.18f,1.214f,.26f,.748f,0);
        stabilizer(.51f,1.042f,1.52f);
        for (float s : {-1.f,1.f}) {
            const V3 inlet{.915f,s*2.222f,1.309f};
            turbine(inlet,1.742f,.328f);
            const V3 prop=inlet-Forward*2.065f;
            g.tube(inlet-Forward*1.784f,prop,.122f,Alloy,10);
            rotorHead(prop,Forward,.769f,5,4*s,.161f,.18f);
            const V3 fork{-6.15f,s*1.134f,1.49f};
            boom({-.34f,s*1.123f,1.148f},fork,.228f,.122f);
            fin(g,{fork+Forward*.47f,{f.tail.x+.152f,s*f.tail.y,f.tail.z},.981f,.423f,.132f,.063f},detail,paint,trim);
            fin(g,{{-5.732f,0,1.49f},fork+Forward*.37f,.68f,.734f,.126f,.086f},detail,belly,paint);
        }
        coaxial(1.952f,2.884f,3.606f,3,.245f);
        wheels();
        break;
    case Craft::Sailfin:
        cabin(-2.63f,-.751f,.668f,2.124f,.438f,2.037f,1.188f,.209f,.474f,0);
        boom({-1.43f,0,1.305f},{-6.311f,0,1.513f},.282f,.147f);
        stabilizer(-4.837f,1.449f,.754f);
        tailRotor(-7.09f,1.513f,.61f,9,true);
        fin(g,{{-3.6f,0,1.394f},{-7.07f,0,3.127f},2.638f,.494f,.136f,.059f},detail,paint,trim);
        turbine({-.19f,0,2.071f},2.316f,.342f);
        mainRotor(0,2.126f,3.062f,3,.237f);
        skids();
        break;
    case Craft::Razorwing:
        cabin(-2.744f,-.245f,.691f,1.931f,.367f,2.47f,1.326f,.188f,.662f,0);
        boom({-2.11f,0,1.414f},{-7.214f,0,1.865f},.241f,.113f);
        stabilizer(.89f,.837f,1.28f);
        for (float s : {-1.f,1.f}) {
            fin(g,{{-5.062f,0,1.684f},{-5.94f,s*1.018f,1.823f},.73f,.285f,.068f,.042f},detail,paint,paint);
            fin(g,{{-.009f,s*2.81f,1.081f},{-.524f,s*2.901f,1.527f},.574f,.186f,.052f,.023f},detail,trim,belly);
        }
        tailRotor(-7.214f,1.865f,.872f,4,false);
        twins({.42f,.61f,1.664f},2.41f,.336f);
        mainRotor(0,1.884f,2.908f,2,.313f);
        wheels();
        break;

    case Craft::H145:
        cabin(-3.027f,-1.719f,1.075f,2.746f,.677f,3.23f,2.039f,.334f,.212f,3);
        boom({-2.202f,0,2.067f},{-6.892f,0,2.209f},.418f,.196f);
        stabilizer(-5.496f,2.163f,.984f);
        tailRotor(-7.887f,2.209f,.746f,10,true);
        twins({.713f,.478f,2.77f},2.857f,.369f);
        mainRotor(0,2.744f,3.74f,5,.288f);
        skids();
        hoist(.413f,2.591f);
        break;
    case Craft::Dolphin:
        cabin(-3.289f,-1.028f,1.033f,2.684f,.593f,2.63f,1.957f,.337f,.51f,3);
        boom({-2.233f,0,1.925f},{-7.814f,0,2.194f},.426f,.207f);
        stabilizer(-6.327f,2.137f,.989f);
        tailRotor(-8.957f,2.194f,.83f,11,true);
        twins({.784f,.429f,2.752f},2.839f,.396f);
        pairs({-1.661f,.939f,.887f},{1.151f,.39f,.308f},paint);
        mainRotor(0,2.729f,3.843f,4,.335f);
        wheels();
        hoist(.785f,2.505f);
        break;
    case Craft::Jayhawk:
        cabin(-4.277f,-2.026f,1.231f,3.189f,.799f,3.85f,2.169f,.396f,.293f,3);
        boom({-3.502f,0,2.158f},{-10.722f,0,3.419f},.49f,.265f);
        stabilizer(-8.778f,3.084f,1.294f);
        tailRotor(-10.722f,3.419f,1.678f,4,false);
        twins({1.668f,.976f,3.362f},3.86f,.528f);
        // Outriggers hold the long-range tanks above the landing struts.
        for (float s : {-1.f,1.f}) {
            fin(g,{{.294f,s*.824f,2.382f},{-.526f,s*2.407f,2.255f},1.531f,1.035f,.271f,.17f},detail,paint,paint);
            g.beam({-1.017f,s*2.21f,2.241f},{-1.017f,s*2.21f,1.885f},.152f,.147f,Dark);
            g.tube({2.611f,s*1.07f,1.624f},{2.12f,s*1.678f,.396f},.132f,paint,10);
        }
        pairs({-.913f,2.205f,1.672f},{1.823f,.364f,.358f},trim);
        mainRotor(0,3.237f,4.914f,4,.537f);
        wheels();
        hoist(1.784f,2.874f);
        break;
    case Craft::AW139:
        cabin(-3.849f,-1.542f,1.218f,3.067f,.736f,2.946f,2.116f,.371f,.473f,4);
        boom({-2.815f,0,2.227f},{-10.025f,0,2.925f},.476f,.207f);
        stabilizer(-7.162f,2.639f,1.075f);
        tailRotor(-10.025f,2.925f,1.207f,4,false);
        twins({.968f,.57f,3.088f},3.232f,.472f);
        pairs({-1.744f,1.188f,1.093f},{1.487f,.436f,.376f},belly);
        mainRotor(0,3.108f,4.671f,5,.431f);
        wheels();
        hoist(1.206f,2.841f);
        break;
    case Craft::Ka32:
        cabin(-4.61f,-2.569f,1.343f,3.215f,.731f,3.793f,2.47f,.411f,.098f,4);
        boom({-3.725f,0,2.54f},{-6.937f,0,2.668f},.531f,.341f);
        stabilizer(-6.066f,2.637f,1.55f,true);
        twins({1.425f,.578f,3.269f},3.778f,.502f);
        pairs({-1.512f,1.27f,1.215f},{1.78f,.418f,.386f},belly);
        coaxial(3.237f,4.267f,5.326f,3,.473f);
        wheels();
        hoist(1.515f,2.947f);
        break;
    case Craft::Puffin:
        cabin(-4.456f,-1.916f,1.385f,3.326f,.884f,2.717f,2.455f,.397f,.318f,3);
        boom({-3.388f,0,2.477f},{-10.113f,0,2.967f},.521f,.233f);
        stabilizer(-7.31f,2.762f,1.262f);
        tailRotor(-10.113f,2.967f,1.421f,5,false);
        twins({.667f,.584f,3.427f},3.415f,.469f);
        // A deep central boat keel and a pair of braced stabilizing floats.
        sideTank({.674f,0,1.08f},{4.262f,1.225f,.692f},belly);
        pairs({-.923f,1.814f,1.139f},{2.191f,.515f,.475f},trim);
        for (float s : {-1.f,1.f}) {
            fin(g,{{.81f,s*.657f,2.068f},{.201f,s*1.871f,1.389f},2.128f,1.26f,.296f,.176f},detail,paint,paint);
            g.tube({-2.13f,s*.979f,2.371f},{-2.154f,s*1.792f,1.349f},.067f,Alloy,9);
        }
        mainRotor(0,3.338f,4.89f,5,.39f);
        wheels();
        hoist(1.449f,3.08f);
        break;

    case Craft::Chinook:
        cabin(-7.379f,-4.127f,1.738f,3.616f,.792f,3.746f,2.649f,.941f,.138f,7);
        tandem(5.479f,-5.903f,3.557f,3);
        // Ribbed cargo ramp upswept to the base of the aft transmission.
        for (float s : {-1.f,1.f}) {
            g.beam({-4.14f,s*.707f,.83f},{-7.414f,s*.453f,1.723f},1.23f,.164f,belly);
            g.tube({-4.195f,s*1.34f,.842f},{-7.426f,s*.905f,1.769f},.061f,Alloy,7);
        }
        wheels();
        break;
    case Craft::KingStallion:
        cabin(-8.353f,-4.721f,2.118f,4.81f,1.013f,3.671f,3.554f,.831f,.361f,5);
        boom({-6.428f,0,3.654f},{-16.11f,0,5.793f},.941f,.441f);
        stabilizer(-12.464f,4.999f,2.187f);
        tailRotor(-16.11f,5.793f,2.505f,4,false);
        twins({2.051f,1.785f,4.243f},4.533f,.752f);
        turbine({-.77f,-.593f,5.019f},4.115f,.633f);
        pairs({-1.588f,2.029f,1.746f},{4.317f,.744f,.603f},belly);
        mainRotor(0,4.891f,7.732f,7,.714f);
        wheels();
        if (detail<2) {
            g.tube({3.637f,1.214f,2.351f},{6.977f,1.772f,2.225f},.086f,Dark,10);
            g.cone({6.977f,1.772f,2.225f},{7.819f,1.812f,2.268f},.097f,.064f,Nickel,10);
        }
        break;
    case Craft::Skycrane:
        cabin(2.046f,3.157f,1.181f,3.284f,.673f,3.39f,2.158f,.839f,.104f,1);
        crane();
        boom({-4.364f,0,3.591f},{-15.168f,0,3.883f},.412f,.198f);
        stabilizer(-11.901f,3.796f,1.483f);
        tailRotor(-15.168f,3.883f,1.973f,4,false);
        twins({1.154f,.874f,4.017f},3.674f,.491f);
        mainRotor(0,4.037f,5.543f,6,.588f);
        wheels();
        break;
    case Craft::Mi26:
        cabin(-10.797f,-6.188f,2.71f,5.486f,1.028f,2.918f,3.916f,.979f,.327f,8);
        boom({-8.421f,0,4.042f},{-21.542f,0,4.967f},1.27f,.511f);
        stabilizer(-16.476f,4.646f,2.612f);
        tailRotor(-21.542f,4.967f,3.242f,5,false);
        twins({3.442f,1.203f,5.487f},6.674f,.926f);
        pairs({-3.119f,2.32f,1.968f},{3.293f,.666f,.613f},paint);
        mainRotor(0,5.572f,7.719f,8,.833f);
        wheels();
        break;
    case Craft::Ironclad:
        cabin(-6.774f,-4.141f,1.982f,4.284f,.876f,4.261f,3.057f,.798f,.51f,4);
        boom({-5.788f,0,3.119f},{-10.19f,0,3.338f},.912f,.459f);
        stabilizer(-9.069f,3.216f,2.213f,true);
        twins({2.213f,.847f,4.407f},4.066f,.649f);
        for (float s : {-1.f,1.f}) {
            g.box({-.134f,s*2.029f,2.049f},{6.367f,.774f,1.027f},Dark);
            Geo rail=g.local(V3{0,s*2.348f,0});
            rail.box({-.142f,0,2.67f},{7.871f,.847f,.173f},paint);
            for (float x : {-3.468f,3.225f}) {
                g.beam({x,s*1.264f,1.745f},{x,s*2.487f,1.657f},.941f,.682f,paint);
                rail.tube({x,0,1.571f},{x,0,2.657f},.197f,Dark,10);
            }
            rail.box({-.098f,0,1.093f},{6.19f,.876f,.127f},belly);
            for (int i=0;i<3;++i) {
                const float x=-2.155f+2.05f*i;
                rail.box({x,s*.216f,1.916f},{1.975f,.649f,1.459f},i==1 ? trim : paint);
                for (float off : {-.725f,.725f}) rail.box({x+off,s*.558f,1.929f},{.135f,.109f,1.476f},Dark);
            }
        }
        coaxial(4.298f,5.881f,7.377f,5,.562f);
        wheels();
        break;
    case Craft::Crossbill:
        cabin(2.216f,3.404f,1.412f,3.645f,.743f,3.889f,2.449f,.997f,.258f,1);
        crane();
        tandem(4.929f,-5.826f,3.731f,4);
        cargo(-1.116f,6.262f,.477f,2.976f,1.269f);
        for (float s : {-1.f,1.f}) {
            for (float x : {-3.866f,1.714f}) {
                g.beam({x,s*.459f,3.571f},{x,s*1.284f,2.833f},.174f,.215f,Alloy);
                g.beam({x,s*1.284f,2.833f},{x,s*2.216f,1.327f},.133f,.164f,Dark);
            }
        }
        wheels();
        break;
    default: break;
    }
}

} // namespace

const Fittings& helicopterFittings(skyport::Craft craft) {
    return HelicopterMounts[int(craft)-int(skyport::Craft::Bell47)];
}

void drawHelicopter(Aircraft& out,skyport::Craft craft,Mat paint,int livery,int detail) {
    const auto kind=skyport::airframe(craft).kind;
    const RGB house=craft==Craft::Jayhawk || craft==Craft::Puffin || craft==Craft::Mi26 ? 0xed5223 :
        craft==Craft::Bell206 ? 0x82342d : kind==Kind::Light ? 0xf6d066 : kind==Kind::Heavy ? 0xffb642 : 0xf2ede0;
    const RGB stripe[]{house,0xd8ac64,0xce352d,0x99f0d1,0xefe9d6};
    const RGB underside[]{kind==Kind::Rescue ? 0x263749u : 0x2c353eu,0x111921,0x334959,0x122e39,0x292528};
    livery=std::clamp(livery,0,LiveryCount-1);
    HelicopterBuilder{out,craft,paint,airwork::enamel(stripe[livery]),airwork::enamel(underside[livery]),detail,livery}.build();
}

} // namespace night

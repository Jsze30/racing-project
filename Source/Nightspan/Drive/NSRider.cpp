#include "NSGame.h"
#include "NSPark.h"

// The rider of a motorcycle after a crash: joints with weight, bones that keep their length, limits as in a real body, and
// muscles that try to reach a pose. The world moves the joints, the muscles only answer.
namespace night {
namespace {

enum Joint {HipL,HipR,ShoulderL,ShoulderR,Head,ElbowL,ElbowR,WristL,WristR,KneeL,KneeR,AnkleL,AnkleR,ToeL,ToeR};
constexpr int Joints=Rider::Joints;
using Pose=Rider::Pose;
constexpr float Hold=19.4f; // The hardest blow they can hold on through, in m/s. The same crash also breaks something on a car.

// Kilograms with helmet and leathers, and how far the skin lies from each joint.
constexpr std::array<float,Joints> Mass{15,15,13,13,7,2.6f,2.6f,1.6f,1.6f,5.5f,5.5f,3,3,1.2f,1.2f};
constexpr std::array<float,Joints> Radius{.12f,.12f,.115f,.115f,.15f,.06f,.06f,.05f,.05f,.075f,.075f,.06f,.06f,.04f,.04f};
constexpr std::pair<int,int> Bones[]{
    {HipL,HipR},{ShoulderL,ShoulderR},{HipL,ShoulderL},{HipR,ShoulderR},{HipL,ShoulderR},{HipR,ShoulderL},
    {ShoulderL,Head},{ShoulderR,Head},{ShoulderL,ElbowL},{ShoulderR,ElbowR},{ElbowL,WristL},{ElbowR,WristR},
    {HipL,KneeL},{HipR,KneeR},{KneeL,AnkleL},{KneeR,AnkleR},{AnkleL,ToeL},{AnkleR,ToeR}};
// Parts of the body that cannot pass through each other.
struct Gap {int a,b; float least;};
constexpr Gap Gaps[]{{KneeL,KneeR,.15f},{AnkleL,AnkleR,.13f},{WristL,WristR,.11f},{WristL,Head,.20f},{WristR,Head,.20f},
    {ElbowL,Head,.21f},{ElbowR,Head,.21f},{Head,HipL,.50f},{Head,HipR,.50f},{KneeL,ShoulderL,.28f},{KneeR,ShoulderR,.28f},
    {AnkleL,Head,.55f},{AnkleR,Head,.55f},{AnkleL,ShoulderL,.52f},{AnkleR,ShoulderR,.52f}};
constexpr float Friction=.66f; // Leather on asphalt.

// Hips to shoulders. X points out of the chest.
Frame trunk(const Pose& x) {
    const V3 low=(x[HipL]+x[HipR])*.5f,up=unit((x[ShoulderL]+x[ShoulderR])*.5f-low,Up);
    const V3 side=x[HipR]-x[HipL]+x[ShoulderR]-x[ShoulderL],across=unit(side-up*dot(side,up),{0,1,0});
    return {low,cross(across,up),across,up};
}

V3 inside(const Frame& f,V3 v) {return {dot(f.x,v),dot(f.y,v),dot(f.z,v)};}

// Without anything to push against, muscles only move one part of the body against another.
// Takes out of these changes whatever would move or turn the body as a whole.
void balance(const Pose& x,Pose& d) {
    V3 center{},push{},turn{};
    float mass=0,xx=0,yy=0,zz=0,xy=0,xz=0,yz=0;
    for (int i=0;i<Joints;++i) {center+=x[i]*Mass[i]; push+=d[i]*Mass[i]; mass+=Mass[i];}
    center*=1/mass;
    push*=1/mass;
    for (int i=0;i<Joints;++i) {
        const V3 r=x[i]-center;
        turn+=cross(r,d[i]-push)*Mass[i];
        xx+=Mass[i]*(r.y*r.y+r.z*r.z); yy+=Mass[i]*(r.x*r.x+r.z*r.z); zz+=Mass[i]*(r.x*r.x+r.y*r.y);
        xy-=Mass[i]*r.x*r.y; xz-=Mass[i]*r.x*r.z; yz-=Mass[i]*r.y*r.z;
    }
    const V3 a{yy*zz-yz*yz,xz*yz-xy*zz,xy*yz-xz*yy},b{a.y,xx*zz-xz*xz,xy*xz-xx*yz},c{a.z,b.z,xx*yy-xy*xy};
    const V3 spin=V3{dot(a,turn),dot(b,turn),dot(c,turn)}/std::max(1.e-3f,xx*a.x+xy*a.y+xz*a.z);
    for (int i=0;i<Joints;++i) d[i]-=push+cross(spin,x[i]-center);
}

// Directions of the right arm and leg, seen from the trunk. The left ones mirror them.
struct Stance {
    V3 arm,fore,thigh,shin,neck;
    Stance toward(const Stance& to,float f) const {
        return {lerp(arm,to.arm,f),lerp(fore,to.fore,f),lerp(thigh,to.thigh,f),lerp(shin,to.shin,f),lerp(neck,to.neck,f)};
    }
};
constexpr Stance Catch{{.78f,.30f,.45f},{.45f,-.25f,.80f},{.50f,.25f,-.78f},{-.60f,.05f,-.75f},{.05f,0,.19f}};
constexpr Stance Tuck{{.80f,-.05f,.25f},{.10f,-.35f,.90f},{.90f,.10f,.28f},{-.60f,0,-.80f},{.12f,0,.15f}};
constexpr Stance Spread{{.20f,.85f,.30f},{.30f,.45f,.80f},{.35f,.45f,-.85f},{-.12f,.10f,-1},{.09f,0,.17f}};
constexpr Stance Loose{{.20f,.50f,-.82f},{.45f,.15f,-.85f},{.20f,.18f,-.96f},{-.22f,0,-.96f},{.05f,0,.19f}};

// Nothing to hold on to: the arms circle and the legs kick, each side at its own pace.
Stance flail(float time,float side) {
    const float arm=7.5f*time+(side>0 ? .4f : 2.3f),leg=6*time+(side>0 ? 0.f : 2.6f);
    return {{.75f*std::cos(arm),.55f,.25f+.70f*std::sin(arm)},{.70f*std::cos(arm+.9f),.25f,.25f+.70f*std::sin(arm+.9f)},
            {.42f+.38f*std::sin(leg),.22f,-.80f},{-.55f-.35f*std::sin(leg+1.1f),0,-.75f},{.06f,0,.18f}};
}

const Pose& bonesOf(Model model) { // How they sit, for the lengths of their bones.
    static const std::array<Pose,ModelCount> all=[] {
        std::array<Pose,ModelCount> out{};
        for (int i=0;i<ModelCount;++i) if (spec(Model(i)).bike) out[i]=saddlePose(Vehicle{.model=Model(i)});
        return out;
    }();
    return all[std::size_t(model)];
}

void pull(Pose& x,int a,int b,V3 change) { // Moves b by this much against a, by their weight.
    const float share=Mass[a]/(Mass[a]+Mass[b]);
    x[b]+=change*share;
    x[a]-=change*(1-share);
}

void solveBody(Pose& x,const Pose& sit) {
    for (const auto& [a,b]:Bones) {
        const V3 d=x[b]-x[a];
        const float now=len(d);
        if (now>1.e-5f) pull(x,a,b,d*(len(sit[b]-sit[a])/now-1));
    }
    for (const Gap& gap:Gaps) {
        const V3 d=x[gap.b]-x[gap.a];
        const float now=len(d);
        if (now<gap.least && now>1.e-5f) pull(x,gap.a,gap.b,d*(gap.least/now-1));
    }
    const Frame body=trunk(x);
    const auto bend=[&](int a,int b,const Frame& axes,auto limit) {
        const V3 bone=x[b]-x[a];
        const float length=len(bone);
        const V3 is=inside(axes,bone)/std::max(1.e-4f,length),may=limit(is);
        if (len2(may-is)>1.e-8f) pull(x,a,b,(axes.vector(unit(may,is))*length-bone)*.6f);
    };
    const V3 mid=(x[ShoulderL]+x[ShoulderR])*.5f,nod=inside(body,x[Head]-mid)-V3{.05f,0,.19f};
    if (const float far=len(nod); far>.13f) x[Head]-=body.vector(nod*(1-.13f/far))*.6f;
    for (int i=0;i<2;++i) {
        const float side=i ? 1.f : -1.f;
        bend(HipL+i,KneeL+i,body,[&](V3 d) {return V3{std::max(d.x,-.28f),side*clamp(side*d.y,-.15f,.72f),std::min(d.z,.62f)};});
        bend(ShoulderL+i,ElbowL+i,body,[&](V3 d) {return V3{std::max(d.x,-.50f),side*std::max(side*d.y,-.35f),d.z};});
        // A knee only bends back, a foot only points forward.
        const V3 thigh=unit(x[KneeL+i]-x[HipL+i],-body.z),hinge=unit(body.y-thigh*dot(body.y,thigh),body.y);
        bend(KneeL+i,AnkleL+i,{{},thigh,hinge,cross(hinge,thigh)},[](V3 d) {return V3{std::max(d.x,-.72f),clamp(d.y,-.15f,.15f),std::max(d.z,.02f)};});
        const V3 shin=unit(x[AnkleL+i]-x[KneeL+i],-body.z),level=unit(hinge-shin*dot(hinge,shin),hinge);
        bend(AnkleL+i,ToeL+i,{{},shin,level,cross(shin,level)},[](V3 d) {return V3{clamp(d.x,-.1f,.72f),clamp(d.y,-.2f,.2f),std::max(d.z,.5f)};});
        const V3 upper=unit(x[ElbowL+i]-x[ShoulderL+i],-body.z);
        const V3 forearm=x[WristL+i]-x[ElbowL+i];
        const float along=dot(forearm,upper),length=len(forearm);
        if (along<-.8f*length) {
            // Keep the plane of the bend. Projecting onto the upper arm alone
            // would fold the glove all the way back into the shoulder.
            const V3 axis=std::abs(dot(body.x,upper))<.9f ? body.x : body.z;
            const V3 outward=unit(forearm-upper*along,unit(axis-upper*dot(axis,upper)));
            const V3 limit=(outward*.6f-upper*.8f)*length;
            pull(x,ElbowL+i,WristL+i,(limit-forearm)*.6f);
        }
        // Arms and knees stay out of the chest.
        for (int j:{ElbowL+i,WristL+i,KneeL+i}) {
            const V3 p=inside(body,x[j]-body.origin);
            const float out=len(p.xy()),room=.13f+Radius[j];
            if (p.z>.02f && p.z<.44f && out<room) pull(x,i ? ShoulderR : ShoulderL,j,body.vector(V3{unit(p.xy(),{1,0})*(room-out),0})*.5f);
        }
    }
}

} // namespace

// One part after the other: hips, trunk, head, upper arms, forearms with the gloves, thighs, shins, boots.
std::array<Frame,Rider::Parts> riderFrames(const Pose& x) {
    std::array<Frame,Rider::Parts> out;
    const Frame body=trunk(x);
    const auto limb=[](V3 from,V3 to,V3 front) {
        const V3 z=unit(to-from,Up),y=unit(cross(z,front),{0,1,0});
        return Frame{from,cross(y,z),y,z};
    };
    const V3 hips=x[HipR]-x[HipL],shoulders=x[ShoulderR]-x[ShoulderL],mid=(x[ShoulderL]+x[ShoulderR])*.5f;
    const auto level=[&](V3 side) {const V3 y=unit(side-body.z*dot(side,body.z),body.y); return Frame{body.origin,cross(y,body.z),y,body.z};};
    out[0]=level(hips);
    out[1]=level(shoulders);
    out[2]=limb(x[Head],x[Head]*2-mid,cross(shoulders,body.z));
    for (int i=0;i<2;++i) {
        // A straight limb has no bend to turn by, so the trunk takes over softly.
        const V3 elbow=((x[ShoulderL+i]+x[WristL+i])*.5f-x[ElbowL+i])*8+body.x*.35f;
        const V3 knee=(x[KneeL+i]-(x[HipL+i]+x[AnkleL+i])*.5f)*8+body.x*.35f;
        out[3+i]=limb(x[ShoulderL+i],x[ElbowL+i],elbow);
        out[5+i]=limb(x[ElbowL+i],x[WristL+i],elbow);
        out[7+i]=limb(x[HipL+i],x[KneeL+i],knee);
        out[9+i]=limb(x[AnkleL+i],x[KneeL+i],knee);
        const V3 toe=unit(x[ToeL+i]-x[AnkleL+i]),y=unit(cross(x[KneeL+i]-x[AnkleL+i],toe),body.y);
        out[11+i]={x[AnkleL+i],toe,y,cross(toe,y)};
    }
    return out;
}

static const StuntPark* riderPark(V3 at) {
    const StuntPark* park=stuntParkAt(at);
    if (!park) return nullptr;
    // As for the bike, don't pull somebody on the street under the deck or outside the wall into the park.
    const V3 p=at-V3{park->center,Shelf};
    V3 in;
    return park->net(p,in)<-1.5f ? nullptr : park;
}

static float glassDepth(const StuntPark& park,V3 p,float radius,V3& in) {
    if (!park.bends(p)) return 0; // The floor already carries the joints.
    if (p.x>park.half.x-park.foot) {
        // Under the arch the nearest way clear can be sideways into the gate or down under its beam.
        // Measure the bend beside the opening so a joint meets the jamb before its centre crosses it.
        const float y=p.y-(park.entrance.y-park.center.y),open=StuntPark::EntranceHalfWidth-radius;
        const V3 through{0,clamp(y,-open,open)-y,std::min(0.f,StuntPark::GateHeight-radius-p.z)};
        if (len2(through)==0) return 0;
        if (park.gate(p)) p.y=park.entrance.y-park.center.y+StuntPark::EntranceHalfWidth;
        const float depth=radius-park.net(p,in);
        if (depth>0 && len2(through)<depth*depth) {
            const float distance=len(through);
            in=through/distance;
            return distance;
        }
        return depth;
    }
    return radius-park.net(p,in);
}

static void throwRider(Vehicle& v) {
    Rider& r=v.rider;
    r.at=saddlePose(v);
    // A bike can be leaned into the glass at the instant of the throw. Move the whole pose clear before
    // deriving joint velocities, so correcting an initial overlap never launches the rider.
    if (const StuntPark* park=riderPark(v.body().origin)) {
        const V3 floor{park->center,Shelf};
        V3 shift{};
        // Clearing the gate beam can bring a different limb against the bend.
        for (int pass=0;pass<3;++pass) {
            const V3 before=shift;
            for (int i=0;i<Joints;++i) {
                V3 in;
                if (const float depth=glassDepth(*park,r.at[i]-floor+shift,Radius[i],in);depth>0) shift+=in*depth;
            }
            if (len2(shift-before)<1.e-8f) break;
        }
        for (V3& joint:r.at) joint+=shift;
    }
    const float hard=len(r.blow);
    const V3 way=unit(r.blow,v.body().x),hip=(r.at[HipL]+r.at[HipR])*.5f;
    // The tank lifts them off, and the hands hold on a moment longer than the seat does.
    const V3 speed=v.velocity+Up*v.heaveRate+r.blow*.96f+Up*std::min(.4f+.15f*hard,3.4f);
    const V3 spin=cross(Up,way)*std::min(.9f+.10f*hard,3.4f)+spinOf(v)*.6f;
    for (int i=0;i<Joints;++i) r.velocity[i]=speed+cross(spin,r.at[i]-hip);
    r.time=r.rest=0;
    r.down=-1;
    r.road=v.road;
    r.free=false;
}

void advanceBody(Rider& r,const Pose& sit,const City& city,std::span<const std::pair<Footprint,V3>> solids,
                 std::span<Shell> shells,const Vehicle* bike,float dt) {
    // From near by: far out in the city a float is too coarse for the little that friction takes in one step.
    const V3 origin{std::round(r.at[HipL].x),std::round(r.at[HipL].y),0};
    Pose x=r.at;
    for (V3& joint:x) joint-=origin;
    r.time+=dt;
    V3 center{},velocity{};
    float mass=0;
    for (int i=0;i<Joints;++i) {center+=x[i]*Mass[i]; velocity+=r.velocity[i]*Mass[i]; mass+=Mass[i];}
    center*=1/mass;
    velocity*=1/mass;
    // After separation the rider and the motorcycle can be on opposite sides of the park.
    const StuntPark* park=riderPark(center+origin);
    const V3 local=park ? origin-V3{park->center,Shelf} : V3{};

    // The deck below each joint, with its curbs.
    const auto floorAt=[&](V3 p,V2* slope,int& road) {
        p+=origin;
        const Hit hit=city.sample(p,r.road);
        if (hit.valid()) {
            p.z=std::min(p.z,hit.groundZ);
            if (hit.distance<=hit.halfWidth && std::abs(hit.groundZ-p.z)<1) road=hit.road;
        }
        if (slope) city.driveHeight(p,hit,slope);
        return city.tireHeight(p,hit,0);
    };
    V2 slope{};
    int road=r.road;
    const float under=floorAt(center,&slope,road);
    std::array<float,Joints> ground;
    for (int i=0;i<Joints;++i) {
        const float plane=under+dot(slope,(x[i]-center).xy());
        int same=road;
        ground[i]=x[i].z<plane+.45f ? floorAt(x[i]+Up*.3f,nullptr,same) : plane;
    }
    r.road=road;
    r.floor=under;
    const V3 normal=unit(V3{-slope,1});
    const V2 over=(center+origin).xy();
    const bool wet=waterAt(over) && under<waterLevel(over)-.5f;
    const float surface=wet ? waterLevel(over) : -1.e6f;

    // What a body does by itself: fight for balance, hold the arms out for the fall, roll up, spread out while it slides, let go.
    const float pace=len(velocity.xy()),high=std::max(0.f,center.z-under-.3f);
    const float left=(velocity.z+std::sqrt(velocity.z*velocity.z+2*Gravity*high))/Gravity; // Seconds to the ground.
    const float ready=r.down<0 ? smooth(.55f,.28f,left) : 0.f;
    const float tucked=smooth(5,10,pace)*smooth(1.1f,.5f,r.down),spread=smooth(1.5f,5.f,pace);
    const float effort=r.down<0 ? 13.f : lerp(3.f,12.f,std::max(tucked,spread));
    Frame wreck=bike ? bike->body() : Frame{};
    wreck.origin-=origin;
    const V3 ahead=unit(velocity-Up*(2.f+.4f*len(velocity)),-Up);

    int steps=std::clamp(int(std::ceil(len(velocity)*dt/.09f)),2,5);
    for (const Shell& shell:shells) steps=std::max(steps,std::min(9,int(std::ceil(len(velocity-shell.velocity)*dt/.09f))));
    const float h=dt/float(steps);
    bool touch=false;
    for (int step=0;step<steps;++step) {
        const Pose from=x;
        std::array<V3,Joints> hit{}; // Where each joint touches something, and how fast it came.
        V3 slip{};
        float rise=0;
        float energy=0,pushed=0;
        for (int i=0;i<Joints;++i) {
            V3& u=r.velocity[i];
            u.z-=Gravity*h;
            u-=u*std::min(1.f,.0045f*len(u)*h);
            if (x[i].z<surface) u+=(V3{0,0,13.f}-u*3.5f)*h; // Leathers and helmet float.
            x[i]+=u*h;
            energy+=Mass[i]*len2(u);
        }
        const Frame body=trunk(x);
        Pose aim{};
        const auto seek=[&](int joint,V3 goal,float strength) {
            const V3 way=(goal-x[joint])*(strength*strength*h*h);
            aim[joint]=way*std::min(1.f,170*h*h/std::max(1.e-9f,len(way)));
        };
        const V3 mid=(x[ShoulderL]+x[ShoulderR])*.5f;
        for (int i=0;i<2;++i) {
            const float side=i ? 1.f : -1.f;
            const Stance pose=r.down<0 ? flail(r.time,side).toward(Catch,ready) : Loose.toward(Spread,spread).toward(Tuck,tucked);
            const auto turned=[&](V3 d,int a,int b) {return body.vector(unit(V3{d.x,side*d.y,d.z}))*len(sit[b]-sit[a]);};
            V3 elbow=x[ShoulderL+i]+turned(pose.arm,ShoulderL+i,ElbowL+i),wrist=x[ElbowL+i]+turned(pose.fore,ElbowL+i,WristL+i);
            // The hands go between the head and whatever comes.
            const V3 shield=x[Head]+ahead*.36f+body.y*(.12f*side);
            wrist=lerp(wrist,shield,ready);
            elbow=lerp(elbow,(x[ShoulderL+i]+shield)*.5f+body.y*(.12f*side),ready);
            seek(ElbowL+i,elbow,effort);
            seek(WristL+i,wrist,effort);
            seek(KneeL+i,x[HipL+i]+turned(pose.thigh,HipL+i,KneeL+i),effort);
            seek(AnkleL+i,x[KneeL+i]+turned(pose.shin,KneeL+i,AnkleL+i),effort);
            aim[Head]=body.vector(pose.neck);
        }
        const V3 nod=mid+aim[Head];
        seek(Head,nod,1.2f*effort);
        balance(x,aim);
        for (int i=0;i<Joints;++i) x[i]+=aim[i];

        const auto stop=[&](int i,V3 n,float depth,V3 moving,float grip=Friction) {
            // Whoever already lies in something comes out of it slowly.
            depth=std::min(depth,std::max(0.f,-dot(x[i]-from[i]-moving*h,n))+.25f*h);
            x[i]+=n*depth;
            const V3 move=x[i]-from[i]-moving*h,slide=move-n*dot(move,n);
            x[i]-=slide*std::min(1.f,grip*depth/std::max(1.e-7f,len(slide)));
            const float speed=-dot(r.velocity[i]-moving,n);
            if (speed>len(hit[i])) hit[i]=n*speed;
            pushed=std::max(pushed,mass*len2(moving));
            return speed;
        };
        for (int pass=0;pass<6;++pass) {
            Pose bent=x;
            solveBody(bent,sit);
            for (int i=0;i<Joints;++i) bent[i]-=x[i];
            balance(x,bent);
            for (int i=0;i<Joints;++i) x[i]+=bent[i];
            for (int i=0;i<Joints;++i) {
                const float deep=(ground[i]+Radius[i]-x[i].z)*normal.z;
                if (deep>0 && deep<.8f) {stop(i,normal,deep,{}); touch=true;}
                // The motorcycle lies around as well, once they have come free of it.
                if (bike && r.time>.3f) for (float along:{-.55f,0.f,.55f}) {
                    const V3 d=x[i]-wreck.point({along,0,.45f});
                    const float far=len(d),deeper=.30f+Radius[i]-far;
                    if (deeper>0 && far>.001f) stop(i,d/far,deeper,bike->velocity+Up*bike->heaveRate);
                }
                for (Shell& shell:shells) {
                    V3 n;
                    const V3 there=x[i]+origin+shell.velocity*(dt-h*float(step+1));
                    const float depth=shell.meets(there,Radius[i],n);
                    if (depth<=0) continue;
                    // A motorcycle is too narrow to carry anybody along. They slip off over the side that they hang on.
                    if (shell.shape->half.y<.9f) {
                        slip=shell.at.y*std::copysign(1.f,dot(center+origin-shell.at.origin+(velocity-shell.velocity)*.3f,shell.at.y));
                        n=unit(n+slip*(.4f-std::min(0.f,dot(n,slip)))+shell.at.x*.2f);
                    }
                    const V3 before=x[i];
                    const float speed=stop(i,n,depth,shell.velocityAt(there),.35f);
                    shell.push-=(x[i]-before)*(Mass[i]/h);
                    r.struck=std::max(r.struck,speed);
                    touch=touch || n.z>.7f;
                }
                for (const auto& [box,moving]:solids) {
                    const V3 base=box.base-origin-moving*(dt-h*float(step+1));
                    const float top=base.z+box.height+Radius[i];
                    if (x[i].z>=top || x[i].z<=base.z-Radius[i]) continue;
                    const V2 f=dir(box.yaw),half=box.size*.5f+V2{Radius[i],Radius[i]};
                    const V2 d=(x[i]-base).xy(),p{dot(f,d),cross(f,d)};
                    const V2 depth{half.x-std::abs(p.x),half.y-std::abs(p.y)};
                    if (depth.x<=0 || depth.y<=0) continue;
                    // Out through the side it came in by.
                    const V2 e=(from[i]-base+moving*h).xy(),was{dot(f,e),cross(f,e)};
                    const bool above=from[i].z+.02f>=top;
                    const bool front=std::abs(was.x)>=half.x-.01f || (std::abs(was.y)<half.y-.01f && depth.x<depth.y);
                    V3 n=above ? Up : front ? V3{f*std::copysign(1.f,p.x),0} : V3{right(f)*std::copysign(1.f,p.y),0};
                    // Close below the top they roll over the edge, with only as much of a lift as that takes.
                    if (!above) n=unit(n+Up*(2.5f*sat(1-(top-x[i].z)/.4f)));
                    const float lift=std::max(x[i].z,from[i].z+3.f*h);
                    stop(i,n,above ? top-x[i].z : front ? depth.x : depth.y,moving);
                    if (!above) x[i].z=std::min(x[i].z,lift);
                    touch=touch || above;
                }
                if (park) {
                    V3 in;
                    if (const float depth=glassDepth(*park,x[i]+local,Radius[i],in);depth>0) {stop(i,in,depth,{}); touch=true;}
                }
            }
        }
        // Caught between two things they sink in a little sooner than they come apart.
        for (int pass=0;pass<6;++pass) for (const auto& [a,b]:Bones) {
            const V3 d=x[b]-x[a];
            if (const float now=len(d),most=1.08f*len(sit[b]-sit[a]); now>most) pull(x,a,b,d*(most/now-1));
        }
        for (int i=0;i<Joints;++i) {
            // Bone limits can move an extremity back through the glass after its last contact.
            if (park) {
                V3 in;
                if (const float depth=glassDepth(*park,x[i]+local,Radius[i],in);depth>0) x[i]+=in*depth;
            }
            if (i<=Head) r.landed=std::max(r.landed,len(hit[i]));
            r.velocity[i]=(x[i]-from[i])/h+slip*(9*h);
            if (const float speed=len(hit[i]); speed>1.5f) r.velocity[i]+=hit[i]*std::min(.12f,2.f/speed);
            rise+=Mass[i]/mass*r.velocity[i].z;
        }
        // However fast the car is, nobody flies over the houses.
        if (!shells.empty() && rise>10) for (V3& u:r.velocity) u.z-=rise-10;
        // Flesh and muscle are no springs.
        Pose loose=r.velocity;
        balance(x,loose);
        const float calm=1-std::exp(-(2.5f+1.1f*effort)*h);
        float after=0;
        for (int i=0;i<Joints;++i) {r.velocity[i]-=loose[i]*calm; after+=Mass[i]*len2(r.velocity[i]);}
        // Only a push makes them faster on the ground, and muscles a little.
        if (const float most=std::max(energy,1.2f*pushed)+800*h; touch && after>most) for (V3& u:r.velocity) u*=std::sqrt(most/after);
    }
    for (int i=0;i<Joints;++i) r.at[i]=x[i]+origin;
    if (touch && r.down<0) r.down=0;
    else if (r.down>=0) r.down+=dt;
    r.rest=(touch || wet) && len(velocity)<.6f ? r.rest+dt : 0;
}

void ride(Vehicle& v,const Vehicle& previous,const City& city,std::span<const std::pair<Footprint,V3>> solids,float dt,bool ours,float forward) {
    if (!spec(v.model).bike) return;
    Rider& r=v.rider;
    if (r.off()) {
        if (v.tumbling || v.overboard) advanceBody(r,bonesOf(v.model),city,solids,{},&v,dt);
        else r={}; // Back in the saddle on the Mac that drives it.
        return;
    }
    // The loop turns the velocity with the bike. Compare in the same frame
    // so riding up the wall doesn't register as a head-on impact.
    V3 incoming=previous.velocity;
    if (previous.onLoop()) {
        Frame before=previous.body(),after=v.body();
        // On a flare the body pitches with the chord while the stored velocity follows the section.
        if (previous.track==v.track && v.track!=Vehicle::Cage) if (const StuntPark* park=stuntParkAt(v.p)) {
            const ParkTrack& track=parkLayout(*park).tracks[std::size_t(v.track)];
            if (track.curlAt(previous.trackAt)!=track.curlAt(v.trackAt)) {
                before=track.at(previous.trackAt,previous.trackSide);
                after=track.at(v.trackAt,v.trackSide);
            }
        }
        incoming=after.vector({dot(incoming,before.x),dot(incoming,before.y),dot(incoming,before.z)});
    }
    // A flaring track turns the velocity into its launch direction. Only a real blow can throw the rider here.
    const bool launch=previous.onLoop() && previous.track!=Vehicle::Cage && v.freeMotion() && !v.tumbling && v.crashDelta==0;
    const bool soft=v.netted || launch || (previous.freeMotion() && !v.freeMotion() && stuntParkAt(v.p));
    const V2 change=soft ? V2{} : (incoming-v.velocity).xy(),lost=unit(change)*std::max(0.f,len(change)-14*dt),nose=dir(v.yaw);
    r.blow=r.blow*std::exp(-dt/.12f)+V3{lost,0};
    // Settle back into the chosen riding position after a bump. Deliberate
    // weight shifts never count as an impact or force a boot off the peg.
    r.swayRate+=V2{dot(nose,lost),cross(nose,lost)}*.7f;
    r.swayRate.x+=((forward-r.sway.x)*144-r.swayRate.x*22)*dt;
    r.swayRate.y-=(r.sway.y*85+r.swayRate.y*9)*dt;
    r.sway+=r.swayRate*dt;
    r.sway={clamp(r.sway.x,-.24f,.45f),clamp(r.sway.y,-.35f,.35f)};
    if (len2(r.sway)<1.e-5f && len2(r.swayRate)<1.e-3f) r.sway=r.swayRate={};
    // At a stop the left foot goes down, in a slow bump the one on that side.
    const float speed=len(v.velocity),side=std::copysign(1.f,r.foot!=0 ? r.foot : std::abs(r.sway.y)>.03f ? r.sway.y : -1);
    r.foot=side*approach(std::abs(r.foot),speed<(r.foot!=0 ? 1.2f : .5f) || (speed<6 && std::abs(r.sway.y)>.063f),4*dt);
    if (ours && !v.tumbling && !v.overboard && len(r.blow)*std::sqrt(v.harm(len(r.blow)))>Hold) {
        const V2 blow{dot(nose,r.blow.xy()),cross(nose,r.blow.xy())};
        v.pitchRate-=clamp(.17f*blow.x,-3.5f,3.5f);
        v.rollRate+=std::copysign(.9f,std::abs(blow.y)>1 ? blow.y : v.roll)+clamp(.12f*blow.y,-2.5f,2.5f);
        startTumble(v);
    }
    if (v.tumbling || v.overboard) throwRider(v);
}

static bool within(const Footprint& box,V3 at,float reach) {
    const V2 d=box.base.xy()-at.xy();
    const float range=.5f*len(box.size)+reach;
    return len2(d)<range*range && box.base.z<at.z+reach && box.base.z+box.height>at.z-reach;
}

void Game::solidsNear(V3 at,float reach,std::vector<std::pair<Footprint,V3>>& out) const {
    const auto add=[&](const Footprint& box) {if (within(box,at,reach)) out.push_back({box,{}});};
    for (int y=cellCoord(at.y)-1;y<=cellCoord(at.y)+1;++y) for (int x=cellCoord(at.x)-1;x<=cellCoord(at.x)+1;++x) {
        if (const Course* fenced=race.fenced(*city))
            if (const auto found=fenced->barricades.find(cellKey(x,y)); found!=fenced->barricades.end())
                for (const Footprint& f:found->second) add(f);
        const auto cell=city->cells.find(cellKey(x,y));
        if (cell==city->cells.end()) continue;
        for (int id:cell->second.lots) if (const Lot& lot=city->lots[id]; lot.landmark==Landmark::None) add(lot.solid(at.z));
        for (const Footprint& f:cell->second.fixtures)
            if (std::none_of(traffic.broken.begin(),traffic.broken.end(),[&](const Breakage& b) {return b.matches(f.base);})) add(f);
    }
}

void Game::rideOn(float dt) {
    meetPeople(dt);
    std::vector<std::pair<Footprint,V3>> solids;
    const auto step=[&](Vehicle& v,const Vehicle& before,bool ours,float forward) {
        solids.clear();
        if (v.rider.off()) {
            const V3 at=v.rider.at[Head];
            const float reach=2.5f+len(v.rider.velocity[Head])*dt;
            const auto add=[&](const Footprint& box,V3 velocity) {if (within(box,at,reach)) solids.push_back({box,velocity});};
            // A hood is low, a roof is high.
            const auto car=[&](V3 p,float yaw,V2 size,float height,V3 velocity) {
                const bool box=height>1.9f;
                add({p,size,yaw,box ? height : .62f*height},velocity);
                if (!box) add({p-V3{dir(yaw)*(.05f*size.x),0},{.5f*size.x,size.y},yaw,height},velocity);
            };
            const auto vehicle=[&](const Vehicle& other) {
                const Spec& s=spec(other.model);
                if (!s.bike) car(other.p,other.yaw,{s.length,s.width},s.height,other.velocity);
            };
            solidsNear(at,reach,solids);
            for (const TrafficCar& c:traffic.cars) car(c.p,c.yaw,{2*c.halfLength(),2*c.halfWidth()},c.height(),c.velocity);
            for (const auto& [part,velocity]:traffic.movers) add(part,velocity);
            vehicle(player);
            for (std::size_t i=0;i<race.opponents();++i) if (race.rivals[i].here) vehicle(race.rivals[i].car);
        }
        ride(v,before,*city,solids,dt,ours,forward);
    };
    step(player,previous,true,-filtered.pitch*(filtered.pitch<0 ? .24f : .20f));
    for (std::size_t i=0;i<race.opponents();++i) {
        auto& r=race.rivals[i];
        if (!r.here) continue;
        // Nobody else looks whether an opponent of a Chase has fallen over.
        if (race.tag() && !r.remote() && spec(r.car.model).bike && !r.car.onLoop() && !r.car.tumbling && !r.car.overboard && std::abs(r.car.roll)>1.2f) startTumble(r.car);
        step(r.car,r.previous,!r.remote(),r.remote() ? r.feed.riderLean : 0.f);
    }
}

} // namespace night

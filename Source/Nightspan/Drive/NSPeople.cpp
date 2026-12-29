#include "NSGame.h"
#include "NSMesh.h"
#include "NSStreetBody.h"
#include <mutex>

// People whom vehicles run into. They fall with the same body as the rider of a motorcycle, lie where they come to rest,
// and get up if the blow was not too hard.
namespace night {
namespace {

using Pose=Rider::Pose;
enum Joint {HipL,HipR,ShoulderL,ShoulderR,Head,ElbowL,ElbowR,WristL,WristR,KneeL,KneeR,AnkleL,AnkleR,ToeL,ToeR};
constexpr float Weight=91;  // Of one body, in kg.
constexpr float Touch=1.7f; // Slower than this a vehicle only pushes them aside, in m/s.
constexpr float Leave=200;  // The player has gone away. Nobody is drawn that far off.
constexpr std::size_t Falling=30,Lying=60; // At once. Beyond that the one longest at rest makes room.

V3 inside(const Frame& f,V3 p) {p-=f.origin; return {dot(f.x,p),dot(f.y,p),dot(f.z,p)};}

Silhouette trace(std::span<const Mesh> parts,V2 half) {
    constexpr int Nx=Silhouette::Along,Ny=Silhouette::Across;
    Silhouette out;
    constexpr float Reach=.09f; // From the skin to the joint.
    out.half=half+V2{Reach+.1f,Reach+.1f};
    const V2 cell{2*out.half.x/Nx,2*out.half.y/Ny};
    std::array<std::array<V2,Ny>,Nx> bare;
    for (auto& row:bare) row.fill({100,-100});
    const auto mark=[&](V3 p) {
        const int i=int(std::floor((p.x+out.half.x)/cell.x)),j=int(std::floor((p.y+out.half.y)/cell.y));
        if (i<0 || j<0 || i>=Nx || j>=Ny) return;
        V2& c=bare[std::size_t(i)][std::size_t(j)];
        c={std::min(c.x,p.z),std::max(c.y,p.z)};
    };
    for (const Mesh& mesh:parts) for (std::size_t t=0;t+2<mesh.indices.size();t+=3) {
        const V3 a=mesh.vertices[mesh.indices[t]].p,b=mesh.vertices[mesh.indices[t+1]].p,c=mesh.vertices[mesh.indices[t+2]].p;
        if (mesh.vertices[mesh.indices[t]].mat.surface==Surface::Shade) continue;
        const float longest=std::sqrt(std::max({len2(b-a),len2(c-b),len2(a-c)}));
        const int n=std::clamp(int(std::ceil(longest/(.7f*std::min(cell.x,cell.y)))),1,60);
        for (int i=0;i<=n;++i) for (int j=0;j<=n-i;++j) mark(a+(b-a)*(float(i)/float(n))+(c-a)*(float(j)/float(n)));
    }
    out.cells=bare;
    for (int i=0;i<Nx;++i) for (int j=0;j<Ny;++j) for (int k=-1;k<=1;++k) for (int l=-1;l<=1;++l) {
        if (i+k<0 || j+l<0 || i+k>=Nx || j+l>=Ny || (k && l)) continue;
        const V2 near=bare[std::size_t(i+k)][std::size_t(j+l)];
        V2& c=out.cells[std::size_t(i)][std::size_t(j)];
        c={std::min(c.x,near.x),std::max(c.y,near.y)};
    }
    return out;
}

} // namespace

const Silhouette& silhouette(Model model) {
    static std::array<std::once_flag,ModelCount> made;
    static std::array<Silhouette,ModelCount> all;
    const std::size_t i=std::size_t(model);
    std::call_once(made[i],[&] {
        FleetMesh car=vehicleMesh(model);
        const Spec& s=spec(model);
        const Vehicle v{.model=model};
        std::vector<Mesh> parts;
        parts.push_back(std::move(car.body));
        parts.push_back(std::move(car.rider));
        if (s.bike) parts.push_back(rivalParts(model,0));
        Mesh wheels;
        for (int w=0;w<4;++w) wheels.append(car.wheels[std::size_t(w)],wheelFrame(v,w));
        parts.push_back(std::move(wheels));
        all[i]=trace(parts,{.5f*s.length,.5f*s.width+(s.bike ? .12f : .06f)});
    });
    return all[i];
}

const Silhouette& silhouette(const TrafficCar& car) {
    static std::array<std::once_flag,32> made;
    static std::array<Silhouette,32> all;
    const std::size_t i=std::size_t(car.body());
    std::call_once(made[i],[&] {
        TrafficCar plain;
        plain.style=car.style;
        plain.id=car.id;
        plain.color=car.color;
        Mesh shell;
        trafficShell({shell},plain,1);
        all[i]=trace({&shell,1},{car.halfLength(),car.halfWidth()});
    });
    return all[i];
}

float Shell::meets(V3 p,float radius,V3& out) const {
    constexpr int Nx=Silhouette::Along,Ny=Silhouette::Across;
    const V2 half=shape->half;
    const V3 l=inside(at,p);
    if (std::abs(l.x)>=half.x || std::abs(l.y)>=half.y || l.z>3.5f || l.z<-.5f) return 0;
    const V2 cell{2*half.x/Nx,2*half.y/Ny},g{(l.x+half.x)/cell.x,(l.y+half.y)/cell.y};
    const int i=std::min(Nx-1,int(g.x)),j=std::min(Ny-1,int(g.y));
    if (!shape->holds(i,j,l.z,radius)) return 0;
    const auto top=[&](int a,int b,float other) {
        if (a<0 || b<0 || a>=Nx || b>=Ny) return other;
        const V2 c=shape->cells[std::size_t(a)][std::size_t(b)];
        return c.x<=c.y ? c.y : other;
    };
    const V2 here=shape->cells[std::size_t(i)][std::size_t(j)];
    // Over the top, square to the slope of the hood or the glass. Between two cells its height goes on evenly.
    const V2 slope{clamp((top(i+1,j,here.y)-top(i-1,j,here.y))/(2*cell.x),-1.6f,1.6f),
                   clamp((top(i,j+1,here.y)-top(i,j-1,here.y))/(2*cell.y),-1.f,1.f)};
    const float level=here.y+slope.x*(g.x-float(i)-.5f)*cell.x+slope.y*(g.y-float(j)-.5f)*cell.y;
    const V3 up=unit(V3{-slope,1});
    float best=std::max(0.f,(level+radius-l.z)*up.z);
    V3 way=up;
    const auto less=[&](float depth,V3 to) {if (depth<best) {best=depth; way=to;}};
    // Out through the nose, the tail or a side.
    for (int s:{-1,1}) {
        int k=i;
        while (shape->holds(k,j,l.z,radius)) k+=s;
        less((s>0 ? float(k)-g.x : g.x-float(k+1))*cell.x,{float(s),0,0});
        k=j;
        while (shape->holds(i,k,l.z,radius)) k+=s;
        less((s>0 ? float(k)-g.y : g.y-float(k+1))*cell.y,{0,float(s),0});
    }
    if (here.x>.45f) less(l.z-here.x+radius,{0,0,-1});
    out=at.vector(way);
    return best;
}

namespace {

// How they get up, in the measure of somebody of ordinary height. The origin lies between the feet they will stand on.
// Each pose has its left side first.
struct Key {V3 hip,shoulder,head,elbow,wrist,knee,ankle,toe;};
struct Rise {std::array<std::array<Key,2>,3> keys;};
constexpr V3 Ankle{0,.12f,.104f},Toe{.14f,.13f,.03f};
constexpr Key SitUp{{-.50f,.095f,.13f},{-.62f,.19f,.56f},{-.55f,0,.80f},{-.78f,.30f,.33f},{-.84f,.30f,.07f},{-.20f,.14f,.42f},Ankle,Toe};
constexpr Key Crouch{{-.20f,.095f,.36f},{.12f,.19f,.68f},{.26f,0,.90f},{.30f,.24f,.45f},{.36f,.16f,.30f},{.20f,.16f,.50f},Ankle,Toe};
constexpr Key Bent{{-.12f,.095f,.66f},{.14f,.19f,1.03f},{.24f,0,1.26f},{.12f,.25f,.75f},{.26f,.18f,.55f},{.22f,.13f,.50f},Ankle,Toe};
constexpr Key AllFours{{-.42f,.095f,.52f},{.02f,.19f,.58f},{.22f,0,.66f},{.04f,.24f,.32f},{.06f,.22f,.06f},{-.42f,.12f,.085f},{-.84f,.12f,.08f},{-.96f,.12f,.05f}};
constexpr Key KneelR{{-.30f,.095f,.50f},{-.10f,.19f,.90f},{-.02f,0,1.15f},{0,.26f,.64f},{.12f,.08f,.58f},{.10f,.12f,.50f},Ankle,Toe};
constexpr Key KneelL{{-.30f,.095f,.50f},{-.10f,.19f,.90f},{-.02f,0,1.15f},{0,.26f,.64f},{.12f,.08f,.58f},{-.38f,.12f,.085f},{-.80f,.12f,.09f},{-.93f,.12f,.05f}};
constexpr Rise FromBack{{{{SitUp,SitUp},{Crouch,Crouch},{Bent,Bent}}}};
constexpr Rise FromFront{{{{AllFours,AllFours},{KneelL,KneelR},{Bent,Bent}}}};

Pose posed(const std::array<Key,2>& key,const Frame& at,V2 slope,float scale) {
    Pose x;
    const auto put=[&](int joint,V3 p,float side) {
        const V3 q=at.point(V3{p.x,p.y*side,p.z}*scale);
        x[std::size_t(joint)]=q+Up*dot(slope,(q-at.origin).xy());
    };
    for (int i=0;i<2;++i) {
        const Key& k=key[std::size_t(i)];
        const float side=i ? 1.f : -1.f;
        put(HipL+i,k.hip,side); put(ShoulderL+i,k.shoulder,side); put(ElbowL+i,k.elbow,side); put(WristL+i,k.wrist,side);
        put(KneeL+i,k.knee,side); put(AnkleL+i,k.ankle,side); put(ToeL+i,k.toe,side);
    }
    put(Head,key[1].head,0);
    return x;
}

Frame trunkOf(const Pose& x) {
    const V3 low=(x[HipL]+x[HipR])*.5f,up=unit((x[ShoulderL]+x[ShoulderR])*.5f-low,Up);
    const V3 side=x[HipR]-x[HipL]+x[ShoulderR]-x[ShoulderL],across=unit(side-up*dot(side,up),{0,1,0});
    return {low,cross(across,up),across,up};
}

// Gives every bone its own length back, from the hips outward. Hands and feet stay where they are if they can.
Pose fitted(const Pose& x,const Pose& rest) {
    Pose out=x;
    const Frame trunk=trunkOf(x),upright=trunkOf(rest);
    const auto carried=[&](int joint) {return trunk.point(inside(upright,rest[std::size_t(joint)]));};
    for (int joint:{HipL,HipR,ShoulderL,ShoulderR}) out[std::size_t(joint)]=carried(joint);
    const V3 neck=(out[ShoulderL]+out[ShoulderR])*.5f,was=(rest[ShoulderL]+rest[ShoulderR])*.5f;
    out[Head]=neck+unit(x[Head]-(x[ShoulderL]+x[ShoulderR])*.5f,trunk.z)*len(rest[Head]-was);
    const auto limb=[&](int root,int middle,int end) {
        const auto at=[&](const Pose& p,int joint) {return p[std::size_t(joint)];};
        const float upper=len(at(rest,middle)-at(rest,root)),lower=len(at(rest,end)-at(rest,middle));
        const V3 from=at(out,root),reach=at(x,end)-from;
        const V3 to=from+unit(reach,-trunk.z)*clamp(len(reach),std::abs(upper-lower)+.03f,upper+lower-.002f);
        out[std::size_t(end)]=to;
        out[std::size_t(middle)]=elbowPosition(from,to,at(x,middle)-(from+to)*.5f,upper,lower);
    };
    for (int i=0;i<2;++i) {
        limb(ShoulderL+i,ElbowL+i,WristL+i);
        limb(HipL+i,KneeL+i,AnkleL+i);
        const auto toe=std::size_t(ToeL+i),ankle=std::size_t(AnkleL+i);
        out[toe]=out[ankle]+unit(x[toe]-x[ankle],trunk.x)*len(rest[toe]-rest[ankle]);
    }
    return out;
}

bool prone(const Pose& x) {return trunkOf(x).x.z<0;}

} // namespace

Rider::Pose Astray::pose(float ahead) const {
    if (standing()) return stance(who);
    if (up<0) {
        Pose x=body.at;
        if (!asleep) for (std::size_t i=0;i<x.size();++i) x[i]+=body.velocity[i]*ahead;
        return x;
    }
    const Rise& rise=prone(body.at) ? FromFront : FromBack;
    std::array<Pose,5> knots;
    knots[0]=body.at;
    for (std::size_t i=0;i<3;++i) knots[i+1]=posed(rise.keys[i],rises,slope,who.scale);
    knots[4]=bones; // How they will stand there.
    // Slow at both ends and on through every pose between.
    const float t=4*smooth(0,1,sat(up)*.92f+.08f*sat(up)*sat(up));
    const int k=std::min(3,int(t));
    const float f=t-float(k);
    const auto knot=[&](int i) -> const Pose& {return knots[std::size_t(std::clamp(i,0,4))];};
    Pose x;
    for (std::size_t i=0;i<x.size();++i) {
        const V3 a=knot(k)[i],b=knot(k+1)[i],in=(b-knot(k-1)[i])*.5f,on=(knot(k+2)[i]-a)*.5f;
        const float g=f*f,h=g*f;
        x[i]=a*(2*h-3*g+1)+in*(h-2*g+f)+b*(3*g-2*h)+on*(h-g);
        // Nothing sinks into the ground on the way.
        x[i].z=std::max(x[i].z,std::min({a.z,b.z,rises.origin.z+dot(slope,(x[i]-rises.origin).xy())+.05f}));
    }
    const Pose sound=fitted(x,bones);
    if (t<.12f) for (std::size_t i=0;i<x.size();++i) x[i]=lerp(x[i],sound[i],t/.12f);
    else x=sound;
    return x;
}

void Game::meetPeople(float dt) {
    if (people.seen.empty() && people.strays.empty() && people.gone.empty()) return;
    std::erase_if(people.gone,[&](const auto& one) {return one.second<seconds;});
    const V3 here=mode()==Mode::Road ? player.p : camera().p;

    // Everything that drives close by. What the bodies give it back goes to the vehicles of this Mac.
    static thread_local std::vector<Shell> shells;
    static thread_local std::vector<Vehicle*> drivers;
    shells.clear();
    drivers.clear();
    const auto vehicle=[&](Vehicle& v,bool ours) {
        if (v.overboard) return;
        shells.push_back({&silhouette(v.model),v.body(),v.velocity+Up*v.heaveRate,spinOf(v)});
        drivers.push_back(ours ? &v : nullptr);
    };
    if (mode()==Mode::Road) vehicle(player,true);
    for (std::size_t i=0;i<race.opponents();++i)
        if (auto& r=race.rivals[i]; r.here && len2(r.car.p-here)<Leave*Leave) vehicle(r.car,!r.remote());
    for (const TrafficCar& c:traffic.cars) if (len2(c.p-here)<Leave*Leave) {
        shells.push_back({&silhouette(c),trafficFrame(*city,c),c.velocity,{0,0,c.yawRate}});
        drivers.push_back(nullptr);
    }
    const auto range=[](const Shell& s) {return len(s.shape->half)+1.2f;};

    const auto ground=[&](V3 p,V2* slope=nullptr) {
        const Hit hit=city->sample(p);
        if (slope) city->driveHeight(p,hit,slope);
        return city->tireHeight(p,hit,0);
    };
    const auto find=[&](unsigned id) {return const_cast<Astray*>(people.stray(id));};
    const auto stray=[&](const Passerby& who) -> Astray& {
        if (Astray* known=find(who.id)) return *known;
        Astray& a=people.strays.emplace_back();
        a.who=who;
        a.who.glance=0;
        a.home=who.p;
        a.homeYaw=who.yaw;
        return a;
    };
    const auto fall=[&](Astray& a,V3 speed,V3 blow) {
        a.bones=stance(a.who);
        if (const auto task=a.who.task; !a.who.empty && (a.who.umbrella || (task>Duty::Idle && task<=Duty::Case))) {
            // It flies some of the way with the vehicle.
            a.settled=0;
            a.load=night::pose(a.who.p,a.who.yaw);
            a.load.origin=a.load.point(V3{.3f,a.who.umbrella ? .15f : 0.f,a.who.task==Duty::Case ? .85f : 1.2f}*a.who.scale);
            a.loadVelocity=speed+blow*(a.who.umbrella ? .35f : .6f)+Up*(.8f+.08f*len(blow));
        }
        a.who.empty=true;
        a.who.seated=false;
        a.who.pace=0;
        a.body={};
        a.body.at=a.bones;
        a.body.velocity.fill(speed);
        a.body.time=0;
        a.body.floor=a.who.p.z;
        a.back=a.asleep=a.stays=false;
        a.velocity={};
        a.up=-1;
        a.looked=0;
    };

    // Who gets hit in this step, and who sees it coming.
    for (std::size_t s=0;s<shells.size();++s) {
        const Shell& shell=shells[s];
        const Vehicle* car=s<drivers.size() ? drivers[s] : nullptr;
        const float speed=len(shell.velocity),reach=range(shell);
        const V2 course=unit(shell.velocity.xy());
        const float ahead=std::min(1.f*speed,30.f);
        for (const Passerby& known:people.seen) {
            const V2 d=known.p.xy()-shell.at.origin.xy();
            const float along=dot(d,course);
            if (len2(d)>(reach+ahead)*(reach+ahead) || along<-reach || std::abs(known.p.z-shell.at.origin.z)>5) continue;
            Astray* lost=find(known.id);
            if (lost && !lost->standing()) continue;
            const Passerby& who=lost ? lost->who : known;
            // Behind a fence the front of a car does not get to them. What comes over it or from behind does.
            if (who.fenced && !lost && dot(dir(who.yaw),shell.at.origin.xy()-who.p.xy())>0 && !(car && car->freeMotion())) continue;
            const V2 pace=lost ? lost->velocity : dir(who.yaw)*(1.3f*who.pace);
            if (len2(d)<reach*reach) {
                const V3 relative=shell.velocity-V3{pace,0};
                const int steps=std::clamp(int(std::ceil(len(relative)*dt/.12f)),1,12);
                const float tall=who.seated ? .78f*who.scale : who.scale;
                bool met=false,shoved=false;
                V3 blow{};
                for (int k=steps-1;k>=0 && !met;--k) for (float z:{.25f,.6f,1.f,1.4f}) {
                    const V3 p=who.p+Up*(z*tall)+relative*(dt*float(k)/float(steps));
                    V3 out;
                    if (shell.meets(p,.12f,out)<=0) continue;
                    const V3 at=shell.velocityAt(p)-V3{pace,0};
                    if (len(at)>Touch || (who.seated && len(at)>.3f)) {met=true; blow=at;}
                    else if (!shoved && !who.seated) {
                        // Hardly moving: it pushes them out of its way on their feet.
                        shoved=true;
                        Astray& a=stray(who);
                        a.back=false;
                        const V2 side=unit(out.xy(),unit(d,{1,0}));
                        a.velocity=side*std::max(.9f,1.2f*dot(at.xy(),side));
                        a.calm=.35f;
                    }
                    break;
                }
                if (met) {
                    fall(stray(who),{pace,0},blow);
                    continue;
                }
            }
            // Those who look step out of its way, if there is still time for it.
            if (speed<4 || along<0 || who.seated || who.look==Passerby::Working || (lost && lost->calm>0)) continue;
            const unsigned nerve=mixBits(who.id^0x51edu);
            if (nerve%5<2) continue;
            const float aside=cross(course,d),wide=shell.shape->half.y+.55f;
            const float left=(along-shell.shape->half.x)/speed;
            if (std::abs(aside)>wide || left<=0 || left>.34f+.07f*float(nerve>>8&3)) continue;
            Astray& a=stray(who);
            a.back=false;
            a.velocity=right(course)*std::copysign(2.6f,aside)+course*.5f;
            a.calm=.55f;
        }
    }

    // Where they would be by now.
    for (const Passerby& home:people.homes) if (Astray* a=find(home.id)) {
        // Whoever fell off a seat stands in front of it.
        a->home=home.p+V3{dir(home.yaw)*(home.seated || home.seat>0 ? .55f : 0.f),0};
        a->homeYaw=home.yaw;
        a->who.rise=home.rise;
        if (a->back) {
            a->who.p=a->home;
            a->who.yaw=home.yaw;
            a->who.pace=home.pace;
            a->who.cycle=home.cycle;
        }
    }

    std::size_t falling=0,lying=0;
    static thread_local std::vector<Shell> close;
    static thread_local std::vector<std::size_t> which;
    for (Astray& a:people.strays) {
        const V3 at=a.standing() ? a.who.p : a.body.at[HipL];
        const float speed=a.standing() ? len(a.velocity) : len(a.body.velocity[HipL]);
        // What stands around does not move, so it is enough to look now and then.
        a.looked-=dt;
        const bool still=a.asleep || a.back;
        if (!still && a.looked<=0) {
            a.around.clear();
            a.looked=speed>8 ? .05f : .15f;
            solidsNear(at+Up*.5f,2.2f+speed*a.looked,a.around);
        }
        close.clear();
        which.clear();
        for (std::size_t s=0;s<shells.size();++s) {
            const float reach=range(shells[s])+1+speed*dt;
            if (len2((shells[s].at.origin-at).xy())>reach*reach || std::abs(shells[s].at.origin.z-at.z)>5) continue;
            close.push_back(shells[s]);
            close.back().push={};
            which.push_back(s);
        }
        const auto walled=[&](V3 p) { // For somebody on their feet.
            for (const auto& [box,moving]:a.around) {
                if (box.base.z>p.z+1.6f || box.base.z+box.height<p.z+.3f) continue;
                const V2 f=dir(box.yaw);
                const auto covers=[&](V3 q) {
                    const V2 d=(q-box.base).xy();
                    return std::abs(dot(f,d))<.5f*box.size.x+.24f && std::abs(cross(f,d))<.5f*box.size.y+.24f;
                };
                if (covers(p) && !covers(a.home)) return true; // Some belong close to a shop window.
            }
            return false;
        };
        const auto lain=[&](V3 p) { // Where somebody else lies, unless the step leads away from them.
            return std::ranges::any_of(people.strays,[&](const Astray& b) {
                return &b!=&a && !b.standing() && len2(b.body.velocity[HipL])<4 && len2(b.body.at[HipL]-p)<4 && std::ranges::any_of(b.body.at,[&](V3 joint) {
                    const float far=len2((joint-p).xy());
                    return far<.4f*.4f && far<len2((joint-a.who.p).xy());
                });
            });
        };
        const auto blocked=[&](V3 p) {
            if (walled(p) || lain(p)) return true;
            V3 out;
            for (const Shell& s:close) for (float z:{.25f,.6f,1.f,1.4f}) if (s.meets(p+Up*z,.3f,out)>0) return true;
            return false;
        };

        if (V3& u=a.loadVelocity; a.settled>=0 && (a.settled<1 || len2(u)>0)) {
            V3& p=a.load.origin;
            u.z-=9.81f*dt;
            if (a.who.umbrella) u*=std::exp(-2.2f*dt); // The canopy brakes it.
            V3 out;
            for (const Shell& s:close) if (s.meets(p+Up*.3f,.3f,out)>0) u={s.velocityAt(p).xy()+out.xy(),u.z};
            if (walled(p+V3{u.xy()*dt,-.8f})) u={0,0,u.z};
            p+=u*dt;
            a.settled=std::min(1.f,a.settled+1.6f*dt);
            if (const float level=ground(p+Up*.3f); p.z<level) {
                p.z=level;
                const float slower=std::exp(-7*dt);
                u={u.xy()*slower,u.z<-1.5f ? -.25f*u.z : 0.f};
                if (a.settled>=1 && len2(u)<.01f) u={};
            }
        }

        if (!a.standing()) {
            // Lying, or on the way up. A vehicle that comes close can still move them.
            const bool touched=(a.asleep || a.up>=0) && !close.empty() && [&] {
                const Pose x=a.up>=0 ? a.pose() : a.body.at;
                V3 out;
                for (const Shell& s:close) if (len2(s.velocity)>.04f || len2(s.spin)>.01f)
                    for (std::size_t i=0;i<x.size();++i) if (s.meets(x[i]-s.velocityAt(x[i])*dt,.07f,out)>0) return true;
                return false;
            }();
            if (touched) {
                if (a.up>=0) a.body.at=a.pose();
                a.up=-1;
                a.asleep=false;
                a.body.rest=0;
                a.looked=0;
            }
            if (a.up>=0) {
                a.up+=dt/lerp(1.9f,3.4f,sat(a.body.struck/Astray::Stays));
                if (a.up<1) continue;
                a.who.p=a.rises.origin;
                a.who.yaw=heading(a.rises.x.xy());
                a.who.pace=a.who.cycle=0;
                a.body={};
                a.calm=-.4f; // They collect themselves before they walk on.
                a.velocity={};
                a.looked=0;
                continue;
            }
            if (a.asleep) {
                ++lying;
                if (a.stays || (a.wait-=dt)>0) continue;
                // Up they get, where there is room for it.
                const bool front=prone(a.body.at);
                const V3 hip=(a.body.at[HipL]+a.body.at[HipR])*.5f;
                const V2 toHead=unit((a.body.at[Head]-hip).xy(),dir(a.who.yaw)),face=front ? toHead : -toHead;
                bool found=false;
                for (int i=0;i<17 && !found;++i) {
                    V3 p=hip+V3{face*((front ? .42f : .50f)*a.who.scale),0};
                    if (i) p+=V3{dir(Tau*float(i)/8)*(i<9 ? .35f : .65f),0};
                    V2 slope;
                    p.z=ground(p,&slope);
                    if (std::abs(p.z-a.body.floor)>.4f || len(slope)>.5f || blocked(p)) continue;
                    found=true;
                    a.rises=night::pose(p,heading(face));
                    a.slope=slope;
                }
                if (!found) {a.wait=1.5f; continue;}
                Passerby then=a.who;
                then.p=a.rises.origin;
                then.yaw=heading(face);
                then.pace=0;
                a.bones=stance(then);
                a.up=0;
                continue;
            }
            ++falling;
            const Pose& sit=a.bones;
            const V3 before=(a.body.at[HipL]+a.body.at[ShoulderR])*.5f;
            const float struck=a.body.struck;
            advanceBody(a.body,sit,*city,a.around,close,nullptr,dt);
            if (a.body.struck>struck+1 && a.body.struck>1.5f && seconds>people.thump.time+.04) people.thump={seconds,before,a.body.struck};
            for (std::size_t i=0;i<close.size();++i) if (Vehicle* v=drivers[which[i]]) {
                // It costs them no more than it takes to carry the body along.
                const Spec& s=spec(v->model);
                V3 push=close[i].push;
                const float most=Weight*(1.2f*(a.body.struck-struck)+25*dt); // The blow, and then no more than dragging them along.
                if (const float hard=len(push); hard>most) push*=most/hard;
                const V2 change=push.xy()/(s.mass+Weight);
                if (len2(change)<1.e-8f) continue;
                v->velocity+=V3{change,0};
                const V2 nose=dir(v->yaw),arm=(before-v->p).xy();
                v->yawRate+=clamp(.4f*cross(arm,change)/(.09f*s.length*s.length),-.25f,.25f);
                if (!v->freeMotion()) {
                    v->pitchRate-=clamp(.10f*dot(nose,change),-.25f,.25f);
                    v->rollRate+=clamp(.10f*cross(nose,change),-.25f,.25f);
                }
                v->impact=std::max(v->impact,.6f*sat(len(change)/1.5f));
            }
            a.stays=a.stays || a.body.struck>Astray::Stays || a.body.landed>11 || a.body.at[Head].z<a.body.floor-.5f;
            float quick=0;
            for (V3 u:a.body.velocity) quick=std::max(quick,len2(u));
            if ((a.body.rest>.5f && quick<.12f) || a.body.rest>2.5f || a.body.time>25) {
                const V3 middle=(a.body.at[HipL]+a.body.at[HipR]+a.body.at[ShoulderL]+a.body.at[ShoulderR])*.25f;
                const bool high=middle.z>a.body.floor+.55f;
                const auto rollOff=[&](V3 off) {
                    for (std::size_t i=0;i<a.body.velocity.size();++i) a.body.velocity[i]+=off*(1+.5f*dot(a.body.at[i]-middle,Up));
                    a.body.rest=0;
                };
                if (high && !close.empty() && a.body.time<25) {
                    // On top of a vehicle. They roll off over the nearer side.
                    const Shell* below=&close.front();
                    for (const Shell& s:close) if (len2(s.at.origin-middle)<len2(below->at.origin-middle)) below=&s;
                    const V3 l=inside(below->at,middle);
                    const bool ahead=l.x>.55f*below->shape->half.x;
                    rollOff((ahead ? below->at.x : below->at.y*std::copysign(1.f,l.y))*1.6f+Up*.5f);
                    continue;
                }
                const V3 hip=(a.body.at[HipL]+a.body.at[HipR])*.5f;
                const auto bench=std::ranges::find_if(a.around,[&](const auto& one) { // Or a planter, or a low wall.
                    const Footprint& box=one.first;
                    const float top=box.base.z+box.height;
                    const V2 d=(hip-box.base).xy();
                    return top>a.body.floor+.2f && top<hip.z+.15f && hip.z<top+.4f &&
                           std::abs(dot(dir(box.yaw),d))<.5f*box.size.x+.1f && std::abs(cross(dir(box.yaw),d))<.5f*box.size.y+.1f;
                });
                if (bench!=a.around.end() && a.body.time<20) {
                    const Footprint& box=bench->first;
                    const Frame top=night::pose(box.base,box.yaw);
                    const V3 l=inside(top,middle);
                    const bool end=.5f*box.size.x-std::abs(l.x)<.5f*box.size.y-std::abs(l.y);
                    rollOff((end ? top.x*std::copysign(1.f,l.x) : top.y*std::copysign(1.f,l.y))*1.4f+Up*.4f);
                    continue;
                }
                if (const Frame trunk=trunkOf(a.body.at); trunk.z.z>.5f && a.stays && a.body.time<20) {
                    // Whoever stays does not sit there, but tips over backward.
                    for (int joint:{ShoulderL,ShoulderR,Head,ElbowL,ElbowR,WristL,WristR}) a.body.velocity[std::size_t(joint)]-=trunk.x*2.2f;
                    a.body.rest=0;
                    continue;
                }
                a.asleep=true;
                a.body.velocity.fill({});
                a.stays=a.stays || high || waterAt(middle.xy());
                Rng rng{a.who.id};
                a.wait=lerp(.5f,4.5f,sat(a.body.struck/Astray::Stays))+rng.range(0,.8f);
            }
            continue;
        }

        // On their feet and on the way back to where they belong.
        Passerby& who=a.who;
        const double clock=(seconds+double(who.id%977u))/11.;
        who.idle=who.look==Passerby::Working ? float(std::fmod(seconds,1000.)) : 5.5f*std::abs(float(clock-std::floor(clock))*2-1);
        if (a.back) continue;
        // On the line of a file they wait until they are back on it, but not where a vehicle stands on it.
        if (who.file>=0 && !blocked(a.home)) a.late+=dt;
        V2 want{};
        if (a.calm>0) {
            a.calm-=dt;
            want=a.velocity;
            if (blocked(who.p+V3{unit(a.velocity)*.35f,0})) a.velocity=want={};
        } else if (a.calm<0) a.calm=std::min(0.f,a.calm+dt);
        else {
            const V2 way=(a.home-who.p).xy();
            const float far=len(way);
            if (far<.12f && std::abs(a.home.z-who.p.z)<.5f) {
                // There. They turn to where they looked before.
                who.yaw+=clamp(wrapAngle(a.homeYaw-who.yaw),-5*dt,5*dt);
                if (std::abs(wrapAngle(a.homeYaw-who.yaw))<.06f) a.back=true;
            } else {
                const float base=heading(way),pace=far>8 ? 1.75f : std::min(1.4f,std::max(.35f,2*far));
                const auto open=[&](float yaw) {return !blocked(who.p+V3{dir(yaw)*std::min(.45f,far),0});};
                const bool straight=open(base);
                a.met+=.3f*dt; // Where they belong may move on.
                if (straight && (a.side==0 || far<a.met-.1f)) {
                    a.side=0;
                    want=dir(base)*pace;
                } else if (far>1.2f || !blocked(a.home)) {
                    // Along the edge of what stands there, always the same way round, until the straight way is open and shorter.
                    float yaw=base;
                    if (a.side==0) {
                        a.met=far;
                        a.side=1;
                        for (float turn=.4f;turn<3;turn+=.4f) if (open(base+turn) || open(base-turn)) {
                            a.side=open(base+turn) ? 1.f : -1.f;
                            break;
                        }
                    } else yaw=(len2(a.velocity)>.01f ? heading(a.velocity) : who.yaw)-.9f*a.side;
                    for (int i=0;i<21;++i,yaw+=.3f*a.side) if (open(yaw)) {want=dir(yaw)*pace; break;}
                } // Else a vehicle stands where they belong, and they wait beside it.
            }
            a.velocity+=(want-a.velocity)*std::min(1.f,6*dt);
        }
        const float pace=len(a.velocity);
        if (pace>.01f) {
            who.p+=V3{a.velocity*dt,0};
            who.yaw+=clamp(wrapAngle(heading(a.velocity)-who.yaw),-7*dt,7*dt);
            who.cycle+=pace*dt/(1.22f*who.scale);
            who.cycle-=std::floor(who.cycle);
            const float level=ground(who.p+Up*.3f);
            if (std::abs(level-who.p.z)<.7f) who.p.z=approach(who.p.z,level,2.5f*dt);
        } else a.velocity={};
        who.pace=sat(pace/1.1f);
        who.rise=0;
    }

    // The player has left them behind.
    std::erase_if(people.strays,[&](const Astray& a) {
        const float far=len((a.standing() ? a.who.p : a.body.at[HipL]).xy()-here.xy());
        const bool down=!a.standing();
        if (far<(a.back ? 150.f : Leave)) return false;
        if (down && a.stays) people.gone[a.who.id]=seconds+600;
        return true;
    });
    if (falling>Falling || lying>Lying) {
        // Too many. Those at rest the longest and out of sight go first.
        const V2 nose=dir(camera().yaw);
        for (auto it=people.strays.begin();it!=people.strays.end();++it) {
            const V2 d=it->body.at[HipL].xy()-camera().p.xy();
            if (!it->asleep || (dot(d,nose)>-4 && len(d)<90)) continue;
            people.gone[it->who.id]=seconds+600;
            people.strays.erase(it);
            break;
        }
    }
}

} // namespace night

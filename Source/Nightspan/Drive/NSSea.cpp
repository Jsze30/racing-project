#include "NSSea.h"
#include "NSBoat.h"
#include "NSSpeedway.h"

namespace night {

SeaChart::Point SeaChart::at(V2 p) const {
    const V2 at=(p-Low)/Step-V2{.5f,.5f};
    const float x=clamp(at.x,0.f,Size-1.001f),y=clamp(at.y,0.f,Size-1.001f);
    const int i=int(x),j=int(y);
    const float u=x-float(i),v=y-float(j);
    const Point *a=&points[std::size_t(j*Size+i)],*b=a+Size;
    const auto mix=[&](float Point::*m) {return lerp(lerp(a->*m,a[1].*m,u),lerp(b->*m,b[1].*m,u),v);};
    return {mix(&Point::shore),mix(&Point::open)};
}

namespace {

constexpr float Reach=SeaChart::Reach;
constexpr float Seaward=-.5f*Pi; // The swell comes in from the south and runs toward the city.

SeaChart makeChart() {
    constexpr int size=SeaChart::Size;
    constexpr float step=SeaChart::Step;
    const auto place=[](int i,int j) {return SeaChart::Low+V2{float(i)+.5f,float(j)+.5f}*step;};
    std::vector<std::uint8_t> wet(size*size);
    for (int j=0;j<size;++j) for (int i=0;i<size;++i) {
        const V2 p=place(i,j);
        wet[std::size_t(j*size+i)]=p.y>=MapHigh.y || p.x>=MapHigh.x || waterAt(p);
    }
    const auto open=[&](int i,int j) {return wet[std::size_t(clamp(float(j),0.f,size-1.f))*size+std::size_t(clamp(float(i),0.f,size-1.f))]!=0;};
    SeaChart chart;
    chart.points.assign(size*size,{Reach,0});

    // Trace the shoreline through every square of four points, and measure from its pieces.
    const auto crossing=[&](int i,int j,int di,int dj) {
        V2 dry=place(i,j),sea=place(i+di,j+dj);
        if (open(i,j)) std::swap(dry,sea);
        for (int n=0;n<12;++n) {
            const V2 mid=(dry+sea)*.5f;
            (waterAt(mid) ? sea : dry)=mid;
        }
        return (dry+sea)*.5f;
    };
    for (int j=0;j+1<size;++j) for (int i=0;i+1<size;++i) {
        V2 cut[4];
        int count=0;
        if (open(i,j)!=open(i+1,j)) cut[count++]=crossing(i,j,1,0);
        if (open(i+1,j)!=open(i+1,j+1)) cut[count++]=crossing(i+1,j,0,1);
        if (open(i,j+1)!=open(i+1,j+1)) cut[count++]=crossing(i,j+1,1,0);
        if (open(i,j)!=open(i,j+1)) cut[count++]=crossing(i,j,0,1);
        constexpr int span=int(Reach/step);
        for (int n=0;n+1<count;n+=2) {
            const V2 a=cut[n],d=cut[n+1]-a;
            for (int y=std::max(0,j-span);y<=std::min(size-1,j+span+1);++y)
                for (int x=std::max(0,i-span);x<=std::min(size-1,i+span+1);++x) {
                    const V2 p=place(x,y);
                    float& shore=chart.points[std::size_t(y*size+x)].shore;
                    shore=std::min(shore,len(a+d*sat(dot(p-a,d)/std::max(1.e-4f,len2(d)))-p));
                }
        }
    }

    // Swell needs room to run. Look back along the ways it can come and see how far it is to land.
    constexpr float room=1100;
    for (int j=0;j<size;++j) for (int i=0;i<size;++i) {
        auto& point=chart.points[std::size_t(j*size+i)];
        if (!open(i,j)) {point.shore=-point.shore;continue;}
        float sum=0,total=0;
        for (int n=-3;n<=3;++n) {
            const float turn=.33f*float(n),weight=std::cos(turn);
            const V2 back=-dir(Seaward+turn);
            float run=0;
            while (run<room && open(int(std::lround(float(i)+back.x*run/step)),int(std::lround(float(j)+back.y*run/step)))) run+=step;
            sum+=weight*std::min(1.f,run/room);
            total+=weight;
        }
        point.open=lerp(.24f,1.f,smooth(0,.95f,sum/total))*lerp(.4f,1.f,smooth(4,70,point.shore));
    }
    // Few ways of looking back leave rays. Blend them away, over the water only.
    for (int n=0;n<8;++n) {
        const auto before=chart.points;
        for (int j=1;j+1<size;++j) for (int i=1;i+1<size;++i) {
            const int at=j*size+i;
            if (!wet[std::size_t(at)]) continue;
            float sum=0;
            int count=0;
            for (int y=-size;y<=size;y+=size) for (int x=-1;x<=1;++x) if (wet[std::size_t(at+y+x)]) {sum+=before[std::size_t(at+y+x)].open;++count;}
            chart.points[std::size_t(at)].open=sum/float(count);
        }
    }
    return chart;
}

} // namespace

const SeaChart& seaChart() {
    static const SeaChart chart=makeChart();
    return chart;
}

Sea::Sea() {
    // Length, height on a clear day in open water, and heading against the wind in degrees.
    constexpr float shapes[Waves][3]={{71,.115f,-8},{53,.125f,14},{37.3f,.125f,-22},{26.1f,.115f,27},
                                      {18.7f,.085f,-38},{12.9f,.058f,9},{8.83f,.036f,44},{6.31f,.022f,-57}};
    Rng rng{0x5ea5u};
    for (int i=0;i<Waves;++i) {
        const float k=Tau/shapes[i][0];
        waves[std::size_t(i)]={dir(Seaward+radians(shapes[i][2]))*k,shapes[i][1],std::sqrt(Gravity*k),Tau*rng.value()};
    }
    tick(0,0,0,0);
}

void Sea::tick(double seconds,float cloud,float rain,float dt) {
    time=seconds;
    // The sea takes its time to get up and to lie down again.
    gale=damp(gale,sat(.25f*cloud+.75f*rain),.12f,dt);
    for (std::size_t i=0;i<waves.size();++i) moments[i]={height(waves[i]),angle(waves[i])};
    led=false;
    if (!patch.live()) return;
    patch.quiet+=dt;
    patch.owed+=dt;
    constexpr float step=2*FixedDt;
    if (patch.owed<step-1.e-6f) return;
    patch.owed=std::max(0.f,patch.owed-step);
    advance(step);
}

namespace {
// In the patch, clear of its rim.
struct Spot {int i,j; float u,v; bool inside;};
Spot spotAt(const Sea::Patch& patch,V2 p) {
    const V2 at=(p-patch.corner())/Sea::Patch::Step;
    constexpr float low=2,high=Sea::Patch::Size-3;
    if (!(at.x>=low && at.x<high && at.y>=low && at.y<high)) return {0,0,0,0,false};
    const int i=int(at.x),j=int(at.y);
    return {i,j,at.x-float(i),at.y-float(j),true};
}
float sample(const std::vector<float>& field,const Spot& s,int di=0,int dj=0) {
    const float* a=field.data()+(s.j+dj)*Sea::Patch::Size+s.i+di;
    const float* b=a+Sea::Patch::Size;
    return lerp(lerp(a[0],a[1],s.u),lerp(b[0],b[1],s.u),s.v);
}
}

// A clear day leaves the long swell and takes the bite out of the short waves.
float Sea::height(const Wave& wave) const {return wave.height*lerp(lerp(.40f,1.2f,smooth(.26f,.12f,len(wave.k))),2.1f,gale);}

float Sea::angle(const Wave& wave,double ahead) const {
    return float(std::remainder(wave.phase-double(wave.rate)*(time+ahead),2*3.14159265358979323846));
}

Swell Sea::at(V2 p) const {
    Swell out;
    out.z=waterLevel(p);
    if (out.z!=0) return out; // The lake is a pond.
    const float open=seaChart().at(p).open;
    for (std::size_t i=0;i<waves.size();++i) {
        const Wave& wave=waves[i];
        const float a=moments[i].height*open;
        const float turn=dot(wave.k,p)+moments[i].angle,c=std::cos(turn),s=std::sin(turn);
        const float fall=a*s*(1+4*Crest*c); // Minus the slope along the wave, per radian.
        out.z+=a*(c+Crest*(2*c*c-1));
        out.slope-=wave.k*fall;
        out.velocity.z+=wave.rate*fall;
        const V2 onward=unit(wave.k)*(a*wave.rate*c);
        out.velocity.x+=onward.x;
        out.velocity.y+=onward.y;
    }
    if (patch.live()) if (const Spot s=spotAt(patch,p); s.inside) {
        const float rate=sample(patch.rise,s);
        out.z+=sample(patch.z,s)+rate*patch.owed;
        out.velocity.z+=rate;
        out.slope+=V2{sample(patch.z,s,1,0)-sample(patch.z,s,-1,0),sample(patch.z,s,0,1)-sample(patch.z,s,0,-1)}/(2*Patch::Step);
    }
    return out;
}

float Sea::foamAt(V2 p) const {
    if (!patch.live()) return 0;
    const Spot s=spotAt(patch,p);
    return s.inside ? sample(patch.foam,s) : 0.f;
}

void Sea::center(V2 p) {
    constexpr int size=Patch::Size,stride=Patch::Stride;
    const auto wanted=[](float at) {return int(std::lround(at/(Patch::Step*stride)))*stride-size/2;};
    const auto corner=[](float at,int now) {return std::abs(at/Patch::Step-float(now+size/2))<.75f*stride;};
    const bool fresh=patch.z.empty() || !patch.live();
    if (!fresh && corner(p.x,patch.x) && corner(p.y,patch.y)) return;
    const int x=wanted(p.x),y=wanted(p.y),dx=x-patch.x,dy=y-patch.y;
    const bool apart=fresh || std::abs(dx)>=size || std::abs(dy)>=size;
    patch.x=x;
    patch.y=y;
    patch.busy.fill(true);
    const SeaChart& chart=seaChart();
    for (auto* field : {&patch.z,&patch.rise,&patch.foam,&patch.press,&patch.open}) {
        spare.assign(size*size,0.f);
        // The solver never updates the outer ring. Carrying a hull's pressure onto
        // that ring would add it to the same wave every step until the patch moves.
        const int edge=field==&patch.open ? 0 : 1;
        if (!apart) for (int j=std::max(edge,-dy);j<std::min(size-edge,size-dy);++j) {
            const int from=std::max(edge,-dx),to=std::min(size-edge,size-dx);
            std::copy_n(field->begin()+(j+dy)*size+from+dx,to-from,spare.begin()+j*size+from);
        }
        field->swap(spare);
    }
    for (int j=0;j<size;++j) for (int i=0;i<size;++i) {
        if (!apart && i+dx>=0 && i+dx<size && j+dy>=0 && j+dy<size) continue;
        patch.open[std::size_t(j*size+i)]=chart.at(V2{float(x+i),float(y+j)}*Patch::Step).shore>0 ? 1.f : 0.f;
    }
}

// The wave equation, with quays that throw waves back and a rim that swallows them.
void Sea::advance(float dt) {
    constexpr int size=Patch::Size;
    constexpr float pull=Patch::Speed*Patch::Speed/(Patch::Step*Patch::Step);
    const float ease=std::exp(-.16f*dt),blend=2.2f*dt,fade=std::exp(-dt/7.f);
    float* const z=patch.z.data();
    float* const rise=patch.rise.data();
    float* const foam=patch.foam.data();
    float* const press=patch.press.data();
    const float* const open=patch.open.data();
    for (int n=0;n<size*size;++n) z[n]+=press[n];
    // Rows without a ripple rest, and wake up when a neighbor moves.
    const auto calm=[&](int j) {return !patch.busy[std::size_t(j-1)] && !patch.busy[std::size_t(j)] && !patch.busy[std::size_t(j+1)];};
    for (int j=1;j+1<size;++j) {
        if (calm(j)) continue;
        const int row=j*size;
        #pragma clang loop vectorize(assume_safety)
        for (int n=row+1;n<row+size-1;++n) {
            const float bend=open[n-1]*(z[n-1]-z[n])+open[n+1]*(z[n+1]-z[n])+open[n-size]*(z[n-size]-z[n])+open[n+size]*(z[n+size]-z[n]);
            rise[n]=(rise[n]+bend*pull*dt)*ease*open[n];
        }
    }
    std::array<bool,Patch::Size> next{};
    for (int j=1;j+1<size;++j) {
        if (calm(j)) continue;
        float most=0;
        const int row=j*size;
        const float edge=sat(float(std::min(j,size-1-j))/Patch::Rim);
        #pragma clang loop vectorize(assume_safety)
        for (int n=row+1;n<row+size-1;++n) {
            const int i=n-row;
            const float near=std::min(edge,float(std::min(i,size-1-i))*(1.f/Patch::Rim));
            const float keep=1-.12f*(1-near)*(1-near);
            const float even=.25f*(rise[n-1]+rise[n+1]+rise[n-size]+rise[n+size]);
            const float rate=lerp(rise[n],even,blend)*keep;
            z[n]=(z[n]-press[n]+rate*dt)*keep;
            // Water that moves fast enough breaks and turns white.
            foam[n]=std::min(1.f,(foam[n]+.6f*dt*std::max(0.f,std::abs(rate)-1.1f))*fade);
            press[n]=0;
        }
        for (int n=row+1;n<row+size-1;++n) most=std::max({most,std::abs(z[n]),std::abs(rise[n]),foam[n]});
        next[std::size_t(j)]=most>.002f;
    }
    patch.busy=next;
}

void Sea::mark(const Boat& boat) {
    const Hull& hull=hullOf(boat.vessel);
    const V2 ahead=dir(boat.yaw);
    const auto& last=marks[(marked+marks.size()-1)%marks.size()];
    auto& head=marks[marked%marks.size()];
    const auto& latest=head.time>last.time ? head : last;
    const float before=time-latest.time<.1 ? latest.slam : 0.f;
    if (boat.slam>1.2f && boat.slam>before+.5f) {
        const double recent=landings[(landed+landings.size()-1)%landings.size()].time;
        const bool fresh=time-recent>.15 || time<recent;
        if (fresh) ++landed;
        landings[(landed+landings.size()-1)%landings.size()]={boat.p,ahead,boat.velocity.xy(),boat.slam,int(boat.vessel),fresh ? time : recent};
    }
    const V3 stem=boat.frame().point({.55f*hull.bow,0,-.6f*hull.draft});
    const float level=at(stem.xy()).z;
    head={boat.p,ahead,boat.velocity.xy(),boat.rise,boat.power,boat.boost,boat.wet,boat.roll,boat.spin.z,level-stem.z,level,boat.slam,int(boat.vessel),time};
    if (time-last.time>=1./16-1.e-6 || time<last.time) ++marked;
}

void Sea::stir(const Boat& boat,float dt) {
    const Hull& hull=hullOf(boat.vessel);
    const V2 ahead=dir(boat.yaw),side=right(ahead);
    const float speed=boat.speed(),pace=std::abs(speed);
    if (pace<.4f && std::abs(boat.power)<.05f && boat.slam<.3f) return;
    if (waterLevel(boat.p.xy())!=0) return;
    if (!led) mark(boat);
    if (!led) center(boat.p.xy()-boat.velocity.xy()*std::min(1.6f,40/std::max(1.f,pace)));
    led=true;
    patch.quiet=0;
    const float length=hull.bow+hull.stern,touch=sat(2*boat.wet);
    // Its weight pushes the water down. At rest that shows nothing, because the hull fills its own hollow.
    // Small hulls leave more than their share, or nobody could jump it.
    // At the speed of its own waves it would pile them up higher and higher.
    const float with=(pace-Patch::Speed)/2;
    const float weight=.62f*std::pow(hull.draft,.42f)*smooth(.8f,6,pace)*(1+pace/28)*touch*(1-.6f*std::exp(-with*with))+.10f*sat(boat.slam/3)*std::min(boat.slam,8.f)*touch;
    const float halfLength=std::max(.9f,.5f*length*lerp(1.f,.55f,boat.rise)),halfWidth=std::max(.8f,1.1f*hull.halfBeam);
    const V2 middle=boat.p.xy()+ahead*(.5f*(hull.bow-hull.stern)-.28f*length*boat.rise);
    // Foam boils behind the screws and runs out along the hull's sides.
    const float wash=touch*(.95f*std::abs(boat.power)*smooth(0,3,pace+4*std::abs(boat.power))+.4f*boat.boost);
    const V2 screw=boat.p.xy()+ahead*(hull.screw.x-.4f);
    const float spread=std::max(.55f,std::abs(hull.screw.y)+.35f*hull.halfBeam);
    const float reach=std::max(length,2*halfWidth)+2;
    const int size=Patch::Size;
    const V2 low=(boat.p.xy()-V2{reach,reach}-patch.corner())/Patch::Step,high=(boat.p.xy()+V2{reach,reach}-patch.corner())/Patch::Step;
    for (int j=std::max(1,int(low.y));j<std::min(size-1,int(high.y)+1);++j)
        for (int i=std::max(1,int(low.x));i<std::min(size-1,int(high.x)+1);++i) {
            const V2 p=V2{float(patch.x+i),float(patch.y+j)}*Patch::Step;
            const auto n=std::size_t(j*size+i);
            if (patch.open[n]==0) continue;
            patch.busy[std::size_t(j)]=true;
            const V2 d=p-middle;
            const float x=dot(d,ahead)/halfLength,y=dot(d,side)/halfWidth,r=x*x+y*y;
            if (r<4) patch.press[n]=std::max(patch.press[n],weight*std::exp(-1.6f*r));
            const V2 b=p-screw;
            const float u=dot(b,ahead),v=dot(b,side)/spread;
            const float boil=wash*sat(1-v*v)*smooth(1.2f+pace*dt,0,std::abs(u));
            const float skirt=.8f*touch*smooth(4,11,pace)*smooth(.45f,0,std::abs(std::abs(dot(d,side))-hull.halfBeam))*smooth(1.1f,.6f,std::abs(x));
            patch.foam[n]=std::max(patch.foam[n],std::max(boil,skirt));
        }
}

void Sea::splash(V3 p,float speed,float radius) {
    if (waterLevel(p.xy())!=0) return;
    if (!spotAt(patch,p.xy()).inside || !patch.live()) center(p.xy());
    patch.quiet=0;
    const int size=Patch::Size,reach=int(3*radius/Patch::Step)+1;
    const V2 at=(p.xy()-patch.corner())/Patch::Step;
    for (int j=std::max(1,int(at.y)-reach);j<std::min(size-1,int(at.y)+reach);++j)
        for (int i=std::max(1,int(at.x)-reach);i<std::min(size-1,int(at.x)+reach);++i) {
            const float r=len2(V2{float(i),float(j)}-at)*Patch::Step*Patch::Step/(radius*radius);
            const auto n=std::size_t(j*size+i);
            patch.busy[std::size_t(j)]=true;
            patch.rise[n]-=patch.open[n]*.55f*speed*(1-r)*std::exp(-r); // As much goes up around it as goes down.
            patch.foam[n]=std::max(patch.foam[n],patch.open[n]*sat(.12f*speed)*std::exp(-.7f*r));
        }
}

// Fifteen columns of water under the hull, each pushed up by how deep it lies and by how fast it closes in.
Hydro hydrodynamics(const Boat& boat,const Hull& hull,const Sea& sea,float dt) {
    Hydro out;
    const Frame body=boat.frame();
    const float length=hull.bow+hull.stern,draft=hull.draft,ahead=dot(boat.velocity,body.x);
    const float pace=hull.plane>0 ? std::abs(ahead)/hull.plane : 0.f;
    const float up=hull.ride==Ride::Plane ? smooth(.55f,1.15f,pace) : 0.f;
    // The bow climbs its own wave on the way up, then comes down again.
    const float hump=(pace-.82f)/.36f,trim=hull.ride==Ride::Plane && ahead>0 ? radians(5.5f)*std::exp(-hump*hump)+radians(2.2f)*up : 0.f;

    struct Column {V3 keel; float share,rest;};
    std::array<Column,15> columns;
    float moment=0,spread=0,total=0,depth=0;
    for (int i=0;i<5;++i) for (int j=-1;j<=1;++j) {
        const float t=float(i)/4,x=lerp(-.92f*hull.stern,.88f*hull.bow,t);
        const float flare=smooth(.55f,1.f,t); // Toward the bow the keel rises and the hull narrows.
        const float rest=draft*(j ? .62f : 1.f)*(1-.55f*flare);
        auto& c=columns[std::size_t(3*i+j+1)];
        // On the plane she runs on her chines, which keep her level.
        c={{x,float(j)*hull.halfBeam*lerp(.74f,.42f,flare),-lerp(rest,rest/(j ? .62f : 1.f),up)},(i==0 || i==4 ? .7f : 1.f)*(j ? 1.f : .9f)*(1-.35f*flare),rest};
        moment+=c.share*rest*x;
        spread+=c.share*rest*x*x;
    }
    for (Column& c : columns) {
        c.share*=std::max(.05f,1-c.keel.x*moment/spread); // She lies level at rest.
        total+=c.share;
    }
    for (Column& c : columns) {c.share/=total;depth+=c.share*c.rest;}

    const float stiff=std::min(Gravity/depth*(1+1.6f*up),.012f/(dt*dt)),ease=2*std::sqrt(stiff);
    const float ceiling=draft+std::min(.45f*hull.height,1.2f*hull.halfBeam),deck=std::min(.3f*hull.height,1.2f*hull.halfBeam);
    const Breach hole=breach(boat);
    // She settles until her deck is awash, most where the water comes in. Masts say nothing about how high that is.
    const float sunk=boat.flooded*std::min({.24f*hull.height,.62f*hull.halfBeam,.65f*hull.eye.z});
    V3 torque{};
    for (const Column& c : columns) {
        const V3 keel=body.vector(c.keel),top=body.vector({c.keel.x,c.keel.y,deck});
        const Swell water=sea.at((boat.p+keel).xy());
        const float under=std::min(water.z-(boat.p.z+std::min(keel.z,top.z))+c.keel.x*std::tan(trim)
            -sunk*std::max(0.f,1+.5f*hole.at.x*c.keel.x/(c.keel.x>0 ? hull.bow : hull.stern)+.6f*hole.at.y*c.keel.y/hull.halfBeam),ceiling);
        if (under<=0) continue;
        const V3 normal=unit(V3{-water.slope,1});
        const V3 motion=boat.velocity+cross(boat.spin,keel)-water.velocity;
        const float closing=-dot(motion,normal),full=sat(under/std::max(.08f,.35f*c.rest));
        out.wet+=c.share*full;
        // Going in is hard, coming out is easy.
        float push=stiff*under+closing*ease*full*(closing>0 ? .52f : .30f);
        if (closing>0) {
            const float hit=closing*closing*full*std::min(1.f,1.1f/(draft+.7f))*.55f;
            push+=std::min(hit,45.f);
            if (closing>out.slam && under<.9f*draft+.25f) {
                out.slam=closing;
                out.slamAt=boat.p+keel;
            }
        }
        push=std::max(push,0.f);
        // Slopes carry her along, but they never take the wheel.
        const V3 force=V3{normal.xy()*(.6f*push),normal.z*push}*c.share;
        out.force+=force;
        torque+=cross(body.vector({c.keel.x,c.keel.y,0}),force); // At the waterline. From the keel it would tip her over.
    }

    // Radii of gyration: slim about the keel, long about the other two.
    const V3 turn{dot(torque,body.x),dot(torque,body.y),dot(torque,body.z)};
    const float kx=.72f*hull.halfBeam,ky=.27f*length;
    const float touch=smooth(0,.22f,out.wet);
    V3 spin{turn.x/(kx*kx)*smooth(.1f,.75f,body.z.z),turn.y/(ky*ky),turn.z/(ky*ky)};
    if (touch>0) {
        const Swell water=sea.at(boat.p.xy());
        const V3 slip=boat.velocity-V3{water.velocity.xy()*.5f,0};
        const float along=dot(slip.xy(),dir(boat.yaw)),across=dot(slip.xy(),right(dir(boat.yaw)));
        const float share=std::abs(along)/std::max(1.f,hull.top),climb=(pace-.72f)/.26f;
        const float drag=hull.thrust*(.16f*share+.84f*share*share+(hull.ride==Ride::Plane ? .14f*std::exp(-climb*climb) : 0.f));
        out.force+=V3{dir(boat.yaw),0}*(-std::copysign(std::min(drag,std::abs(along)/dt*.2f),along)*touch);
        out.force+=V3{right(dir(boat.yaw)),0}*(-across*std::min(hull.grip,.4f/dt)*touch);
        spin.z-=.45f*dot(boat.spin,body.z)*touch;
        spin.x-=.8f*dot(boat.spin,body.x)*touch;
        // A steadying hand toward the surface. On her side or upside down she comes round by herself.
        const float tilt=body.y.z-dot(water.slope,body.y.xy());
        spin.x-=(body.z.z>.3f ? 5*tilt : std::copysign(12.f,tilt)+1.8f*dot(boat.spin,body.x))*touch;
    }
    out.torque=body.vector(spin);
    return out;
}

std::array<Mesh,2> seaSheet(int detail) {
    constexpr int levels=4,half=256; // Metres to the end of the fine part. The waves have faded out before.
    std::array<Mesh,2> out;
    Mat water{0x163441,.16f,0,0,Surface::Water};
    water.shelter=255; // Tells it from the flat water of the tiles, which stays undrawn.
    for (int level=0;level<levels;++level) {
        const int across=half/(1<<(levels-1-level)),inner=level ? across/2 : 0; // Half its size, and half of the hole in it.
        const float step=(detail ? 1.f : .5f)*float(1<<level);
        const int count=int(float(across)/step),hole=int(float(inner)/step);
        Geo g{out[0]};
        std::vector<std::uint32_t> ids(std::size_t((2*count+1)*(2*count+1)),~0u);
        const auto corner=[&](int i,int j) {
            auto& id=ids[std::size_t((j+count)*(2*count+1)+i+count)];
            if (id==~0u) id=g.vertex({float(i)*step,float(j)*step,0},Up,{},water);
            return id;
        };
        // Fans of eight around every other point. On the outer edge they leave out the middle, where the next ring has none.
        for (int j=1-count;j<count;j+=2) for (int i=1-count;i<count;i+=2) {
            if (std::abs(i)<hole && std::abs(j)<hole) continue;
            constexpr int around[8][2]={{-1,-1},{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0}};
            const auto left=[&](int k) {
                const int x=i+around[k][0],y=j+around[k][1];
                return k%2 && ((around[k][0] && std::abs(x)==count) || (around[k][1] && std::abs(y)==count));
            };
            const auto middle=corner(i,j);
            for (int k=0;k<8;++k) {
                if (left(k)) continue;
                const int next=left((k+1)%8) ? (k+2)%8 : (k+1)%8;
                g.face(middle,corner(i+around[k][0],j+around[k][1]),corner(i+around[next][0],j+around[next][1]));
            }
        }
    }
    // Beyond, frames that share the points along the edge and widen toward the horizon.
    Geo g{out[1]};
    const int count=2*half/(detail ? 16 : 8);
    const auto edge=[&](int n) {
        const int side=n/count%4;
        const float t=float(half)*(2*float(n%count)/float(count)-1),h=float(half);
        return side==0 ? V2{t,-h} : side==1 ? V2{h,t} : side==2 ? V2{-t,h} : V2{-h,-t};
    };
    constexpr float reach[]={1,2.5f,8,32,172,800,4000,20000,100000}; // As far as the sky goes for a plane, see NSLighting.
    for (std::size_t ring=0;ring<std::size(reach);++ring) for (int n=0;n<4*count;++n) {
        const auto id=g.vertex({edge(n)*reach[ring],0},Up,{},water);
        if (!ring) continue;
        const auto after=id-std::uint32_t(n)+std::uint32_t((n+1)%(4*count)),row=std::uint32_t(4*count);
        g.face(id-row,id,after);
        g.face(id-row,after,after-row);
    }
    return out;
}

} // namespace night

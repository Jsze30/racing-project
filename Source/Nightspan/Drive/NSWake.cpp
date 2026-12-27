#include "NSSea.h"
#include "NSBoat.h"

// Everything white that a hull throws up: bow wave, spray, rooster tail, wash and the long trail behind it. All of it
// follows from where she was when the water left her, so a replay and every frame rate show the same drops.
namespace night {

// The night sky lights drops from all around, and the sheet of the sea only from above.
V3 skylight(const City& city,V3 p,float daylight) {
    const V3 light=airLight(city,p,daylight);
    return {light.x*lerp(1.6f,1.f,daylight),light.y*lerp(1.5f,1.f,daylight),light.z*lerp(1.85f,1.f,daylight)};
}

namespace {
using Mark=Sea::Hullmark;

constexpr V3 Breeze{.35f,-1.1f,0};
constexpr float TrailLife=26;
constexpr float Carry=.58f; // Share of her speed that the spray takes along. With less, all of it would fly behind the eye that follows her.

// Marks run in a ring. This finds the hull at any moment between them.
struct Log {
    const Sea& sea;
    std::size_t newest=0,oldest=0;
    bool any=false;
    explicit Log(const Sea& s):sea(s) {
        const std::size_t size=s.marks.size();
        const Mark &head=s.marks[s.marked%size],&last=s.marks[(s.marked+size-1)%size];
        newest=head.time>last.time || !s.marked ? s.marked : s.marked-1;
        oldest=newest>size-2 ? newest-(size-2) : 0;
        any=mark(newest).time>=0;
    }
    const Mark& mark(std::size_t i) const {return sea.marks[i%sea.marks.size()];}
    static bool joined(const Mark& a,const Mark& b,double most) {
        const float dt=float(b.time-a.time);
        return a.hull==b.hull && dt>0 && dt<most && len(b.p.xy()-a.p.xy())<1.5f*dt*std::max(len(a.velocity),len(b.velocity))+2;
    }
    bool at(double t,Mark& out) const {
        const double back=mark(newest).time-t;
        if (!any || back<-.02) return false;
        std::size_t i=newest-std::min(newest-oldest,std::size_t(std::max(0.,back*16)));
        while (i<newest && mark(i+1).time<=t) ++i;
        while (i>oldest && mark(i).time>t) --i;
        const Mark& a=mark(i);
        if (i==newest) {out=a;return true;}
        const Mark& b=mark(i+1);
        if (a.time>t || !joined(a,b,.2)) return false;
        const float dt=float(b.time-a.time),f=float(t-a.time)/dt,g=1-f;
        const auto mix=[&](float Mark::*m) {return lerp(a.*m,b.*m,f);};
        out=b;
        out.p=V3{a.p.xy()*(g*g*(1+2*f))+b.p.xy()*(f*f*(3-2*f))+(a.velocity*(f*g*g)-b.velocity*(f*f*g))*dt,lerp(a.p.z,b.p.z,f)};
        out.ahead=unit(lerp(a.ahead,b.ahead,f),b.ahead);
        out.velocity=lerp(a.velocity,b.velocity,f);
        for (float Mark::*m : {&Mark::rise,&Mark::power,&Mark::boost,&Mark::wet,&Mark::roll,&Mark::turn,&Mark::dig,&Mark::level,&Mark::slam}) out.*m=mix(m);
        out.time=t;
        return true;
    }
};

const Hull& hullOf(const Mark& m) {return night::hullOf(Vessel(m.hull));}
float girth(const Hull& h) {return std::sqrt(h.halfBeam);} // From .8 for a jet ski to 2.4 for the biggest yacht.
bool screwed(const Hull& h) {return h.drive==Drive::Jet || h.drive==Drive::Screw || h.drive==Drive::Outboard;}

// She may skip from crest to crest without the water behind her tearing off each time.
float touch(const Mark& m) {
    const Hull& h=hullOf(m);
    const float draft=h.draft;
    if (h.ride==Ride::Hover) return smooth(1.8f,.8f,m.p.z-m.level); // Her cushion presses on it from above.
    return std::max(sat(2.5f*m.wet),smooth(.5f+draft,.1f+.6f*draft,m.p.z-m.level));
}

struct Cast {V3 from{},launch{}; float force=0;};
V3 flown(const Cast& c,float share,float age,float drag=.55f) {
    const float slow=age/(1+drag*age);
    return c.from+V3{c.launch.xy()*slow,c.launch.z*share*age-.5f*Gravity*age*age};
}

// The water that leaves her on one side where she cuts into it.
Cast bow(const Mark& m,float side) {
    const Hull& h=hullOf(m);
    const V2 across=right(m.ahead)*side;
    const float pace=std::max(0.f,dot(m.velocity,m.ahead)),share=pace/(h.plane>0 ? h.plane : .85f*h.top),size=girth(h);
    // She digs in where a wave comes up to meet her, and pushes most to where she slides.
    const float plunge=smooth(.9f,2.1f,m.dig/h.draft)*smooth(.3f,.8f,share);
    const float carve=dot(m.velocity,across)-.10f*side*m.turn*pace;
    const float more=carve>0 ? 1+1.2f*sat(carve/5) : 1-.6f*sat(-carve/4);
    Cast out;
    out.force=touch(m)*smooth(.2f,1.f,share)*(h.ride==Ride::Foil ? lerp(1.f,.22f,m.rise) : h.ride==Ride::Hover ? .3f : 1.f);
    const float up=size*std::min(2.8f+.14f*pace,8.f)*std::sqrt(out.force*more)*(1+.45f*plunge)*(h.ride==Ride::Displace ? 1.3f : 1.f);
    const float along=lerp((h.ride==Ride::Displace ? .84f : .70f)*h.bow,-.14f*h.stern,m.rise)+.35f*h.bow*plunge*m.rise;
    out.from=V3{m.p.xy()+m.ahead*along+across*(h.halfBeam*lerp(h.ride==Ride::Displace ? .44f : .56f,.90f,m.rise)),m.level-.06f*size};
    out.launch=V3{m.velocity*Carry+across*((1.05f*up+.045f*pace)*lerp(1.f,more,.6f)),up};
    return out;
}

// As torn(V3), with two roots in place of three powers, because hundreds of corners ask every frame.
Mat froth(V3 light,float opacity,float tear,float body=1) {
    const float top=std::max({light.x,light.y,light.z,.001f});
    const auto channel=[&](float v) {const float root=std::sqrt(v/top); return RGB(255*(.82f*root+.18f*std::sqrt(root))+.5f);};
    return torn(channel(light.x)<<16 | channel(light.y)<<8 | channel(light.z),top,opacity,body,tear);
}
// How a puff of water looks: clear and green where it is still whole, white where it has torn into drops.
V3 milky(V3 light,float white) {return lerp(V3{.19f*light.x,.40f*light.y,.43f*light.z},light,white);}
} // namespace

void Sea::draw(Mesh& out,const City& city,const Frame& eye,double ahead,int detail,float daylight,V3 sun) const {
    const Log log{*this};
    const double moment=time+ahead;
    if (!log.any || moment-log.mark(log.newest).time>TrailLife) return;
    const Geo g{out};
    const bool high=detail==0;
    Mark here=log.mark(log.newest);
    log.at(moment,here);
    const Hull& hull=hullOf(here);
    const float size=girth(hull),length=hull.bow+hull.stern,dark=1-daylight;
    const V2 abeam=right(here.ahead);

    // The noise runs with the water. Whole repeats less, because the mesh keeps few digits of them this far out.
    const auto grain=[&](V2 p,float repeat) {
        const V2 q=p/repeat,e=eye.origin.xy()/repeat;
        return V2{q.x-std::round(e.x),q.y-std::round(e.y)};
    };

    // The trail. Around the boat the sheet of the sea shows its own foam, and this takes over where that ends.
    {
        const V3 light=skylight(city,{here.p.xy(),500},daylight); // Of the sky alone, lamps never reach that high.
        const float run=len(here.velocity);
        const V2 middle=here.p.xy()-here.velocity*std::min(1.6f,40/std::max(1.f,run));
        constexpr float columns[][2]={{-1,0},{-.62f,.92f},{0,1},{.62f,.92f},{1,0}}; // Place and share of the foam.
        constexpr int count=int(std::size(columns));
        const Mark* before=nullptr;
        std::uint32_t row=0;
        float shown=0;
        for (std::size_t i=log.newest;;--i) {
            const Mark& m=log.mark(i);
            const float age=float(moment-m.time);
            if (age>TrailLife) break;
            const Hull& h=hullOf(m);
            const V2 gap=m.p.xy()-middle;
            const float far=len(m.p.xy()-eye.origin.xy()),distance=len(m.p-eye.origin),pace=len(m.velocity);
            std::size_t stride=1;
            for (const float want=far<240 ? (high ? 4.f : 7.f) : 24.f;stride<8 && float(stride)*pace<16*want;) stride*=2;
            if (i%stride==0) {
                const bool behind=dot(m.p-eye.origin,eye.x)<-70; // Further than the longest piece reaches forward.
                const float beyond=behind ? 0.f : smooth(50,66,std::max(std::abs(gap.x),std::abs(gap.y)));
                const float foam=beyond*touch(m)*std::min(.95f,.34f*smooth(4,11,pace)+.62f*std::abs(m.power)*(screwed(h) ? 1.f : .35f)+.2f*m.boost)
                                *std::exp(-age/10)*smooth(TrailLife,.55f*TrailLife,age);
                const bool on=before && Log::joined(m,*before,1.2);
                const float veil=smooth(120,650,distance); // From afar the noise is even, and only the rest of it counts.
                const float half=.8f*h.halfBeam+.62f*girth(h)*std::sqrt(age);
                const V2 across=right(m.ahead);
                const float close=1-smooth(150,235,far); // The sheet lies flat from there on.
                float z[3]{};
                if (close>0 && (foam>0 || shown>0)) for (int k=0;k<3;++k) z[k]=at(m.p.xy()+across*(half*float(k-1))).z*close;
                const auto next=std::uint32_t(out.vertices.size());
                for (int k=0;k<count;++k) {
                    const V2 p=m.p.xy()+across*(half*columns[k][0]);
                    const float height=(k%2 ? .5f*(z[k/2]+z[k/2+1]) : z[k/2])+.04f+.0009f*distance;
                    const float cover=foam*columns[k][1]*(k==2 ? lerp(1.f,.62f,sat(age/9)) : 1.f);
                    g.mesh.vertices.push_back({{p,height},Up,grain(p,5.3f),froth(light*.88f,.85f,-lerp(.75f,.10f,veil),lerp(.75f,.62f,veil)*cover)});
                }
                if (on && (foam>.004f || shown>.004f)) for (std::uint32_t k=0;k+1<count;++k) {
                    out.indices.insert(out.indices.end(),{row+k,next+k+1,row+k+1,row+k,next+k,next+k+1});
                }
                before=&m;
                row=next;
                shown=foam;
            }
            if (i==log.oldest) break;
        }
    }

    const float away=len(here.p-eye.origin),seen=smooth(620,430,away);
    if (seen<=0) return;
    const V3 air=skylight(city,here.p+Up*(1+size),daylight);
    // At night her own lights shine into it: red to port, green to starboard, white astern.
    const V3 lampside{here.p.xy()+here.ahead*(.6f*hull.bow),here.p.z+.35f*hull.height},lampstern{here.p.xy()-here.ahead*hull.stern,here.p.z+.35f*hull.height};
    const auto lit=[&](V3 p) {
        // Drops throw most of the light on past them, so spray shines when one looks through it at the sun.
        const float through=sat(dot(unit(p-eye.origin),sun));
        const V3 sky=air*(.90f+1.1f*through*through*through*through);
        if (dark<=0) return sky;
        const V3 fore=p-lampside,aft=p-lampstern;
        const float bright=.17f*dark/(1+len2(fore)/(size*size)),white=.42f*dark*sat(.5f-dot(aft.xy(),here.ahead))/(1+len2(aft)/(2*size*size));
        return sky+(dot(fore.xy(),abeam)<0 ? V3{1,.10f,.05f} : V3{.08f,1,.35f})*bright+V3{1,.94f,.82f}*white;
    };
    // Nothing may hide the boat from whoever follows her, nor the way ahead of her. What lies lower than she does may stay.
    const V3 aim=V3{here.p.xy(),here.p.z}-eye.origin;
    const V2 sideways=right(unit(aim.xy(),here.ahead));
    const float reach=std::abs(dot(here.ahead,sideways))*.5f*length+std::abs(dot(abeam,sideways))*hull.halfBeam;
    const float follow=smooth(6*length+30,3*length+15,away),tall=std::min(hull.height,.35f*length+1);
    const auto clear=[&](V3 p) {
        const V3 from=p-eye.origin;
        const float along=dot(from,aim)/std::max(1.f,len2(aim));
        if (along<.02f || along>=1) return seen;
        const V3 there=from/along-aim;
        // It may stand up around her and thinly above her, but not in front of her.
        const float cover=smooth(.05f*tall,.5f*tall,there.z)*lerp(.97f,.75f,smooth(1.1f*tall,1.9f*tall,there.z))*smooth(1.15f*reach+.5f,.8f*reach,std::abs(dot(there.xy(),sideways)))*smooth(1,.92f,along);
        return seen*(1-follow*cover);
    };
    // Every source counts its own beats, so many a second, for as long as its water flies.
    const auto each=[&](double rate,float life,std::uint32_t seed,auto&& make) {
        const auto last=std::int64_t(std::floor(moment*rate));
        for (std::int64_t k=last,end=last-std::int64_t(double(life)*rate)-1;k>=end;--k) {
            Rng rng{mixBits(std::uint32_t(k)*977u+seed)};
            const double when=(double(k)+.8*double(rng.value()))/rate;
            const float age=float(moment-when);
            Mark m;
            if (age>0 && age<life && log.at(when,m)) make(m,age,rng,k);
        }
    };
    std::vector<Puff> cloud;
    cloud.reserve(700);
    const auto puff=[&](V3 p,V3 reaches,float radius,float white,float opacity,float tear,Rng& rng,float relief=.3f,float fine=1.15f) {
        const float depth=dot(p-eye.origin,eye.x);
        if (depth<=0) return;
        opacity*=clear(p)*smooth(.6f,3.5f,depth-radius); // None may whiten the whole picture.
        if (opacity>.01f) cloud.push_back({p,reaches,radius,froth(milky(lit(p),white)*rng.range(.8f,1.08f),opacity,tear),{rng.value(),rng.value()},fine/radius,relief});
    };

    // Two sheets of water leave the hull and fall back into the sea. They hang together where they start.
    constexpr int shares=5;
    const float flight=2.4f*size; // Seconds that water from the bow stays up at most. None may vanish in the air.
    const double beat=(high ? .055 : .10)*double(size);
    const int beats=int(double(flight)/beat)+1;
    for (const float side : {-1.f,1.f}) {
        std::uint32_t row=0;
        bool joined=false;
        for (int i=0;i<=beats;++i) {
            const double when=i ? (std::floor(moment/beat)-double(i-1))*beat : moment;
            const float age=float(moment-when);
            Mark m;
            if (!log.at(when,m)) {joined=false;continue;}
            Cast c=bow(m,side);
            // No two beats throw equally far, so the edge is ragged.
            Rng rng{mixBits(std::uint32_t(std::int64_t(std::floor(moment/beat))-i+1)*977u+(side<0 ? 11u : 29u))};
            const float jag=rng.range(.62f,1.12f);
            c.launch={m.velocity*Carry+(c.launch.xy()-m.velocity*Carry)*lerp(1.f,jag,.6f),c.launch.z*jag};
            const float life=2*c.launch.z/Gravity+.05f,share=sat(age/life);
            if (share>=1 && !joined) continue;
            const auto next=std::uint32_t(out.vertices.size());
            for (int j=0;j<shares;++j) {
                const float edge=float(j)/(shares-1);
                Cast part=c;
                part.launch={m.velocity*Carry+(c.launch.xy()-m.velocity*Carry)*lerp(.22f,1.f,edge),c.launch.z};
                const V3 p=flown(part,edge,age);
                const float body=smooth(0,.35f,c.force)*(1-.97f*edge)*smooth(.80f,.05f,share)*rng.range(.85f,1.05f)
                                *lerp(1.f,smooth(0,.6f,edge),smooth(0,.22f,share)); // Once it has left the hull, no side of it ends in a line.
                g.mesh.vertices.push_back({p,Up,grain(c.from.xy()+unit((c.launch.xy()-m.velocity*Carry))*(edge*.30f*len(c.launch.xy()-m.velocity*Carry)),.95f*size),
                    froth(milky(lit(p),sat(.40f+.35f*edge+1.1f*share)),.58f*clear(p)*smooth(.75f,.2f,share)*smooth(2,11,len(p-eye.origin)),.24f,body)}); // Right at the lens one would see its grain.
            }
            if (joined && share<1) for (std::uint32_t j=0;j+1<shares;++j)
                out.indices.insert(out.indices.end(),{row+j,next+j+1,row+j+1,row+j,next+j,next+j+1});
            row=next;
            joined=share<1;
        }
    }
    // Along their upper edge they tear into clouds and drops.
    for (const float side : {-1.f,1.f}) {
        const auto seed=side<0 ? 0x51a3u : 0x9b17u;
        // Most of it is fine and gone at once. Only a few larger clumps hang together, close to the hull.
        each(double(high ? 92 : 36)/double(size),.62f*size,seed,[&](const Mark& m,float age,Rng& rng,std::int64_t k) {
            Cast c=bow(m,side);
            const bool clump=k%7==0;
            const float lead=clump ? rng.range(.25f,.6f) : rng.range(.3f,1.15f);
            const float life=std::min(2*c.launch.z*lead/Gravity+.12f,size*rng.range(.34f,.62f)),share=age/life;
            if (share>=1 || c.force<.02f) return;
            c.launch={m.velocity*Carry+(c.launch.xy()-m.velocity*Carry)*(lead*rng.range(.75f,1.15f)),c.launch.z};
            c.from+=V3{m.ahead*(rng.range(-.13f,.13f)*length),0};
            const V3 p=flown(c,lead,age);
            const float radius=size*(clump ? .15f+.30f*std::sqrt(share) : .06f+.27f*std::sqrt(share))*rng.range(.7f,1.3f);
            puff(p+Up*(.3f*radius),V3{c.launch.xy()-m.velocity,c.launch.z*lead-Gravity*age}*.026f,radius,sat(.62f+share),
                 (clump ? .55f : .46f)*std::sqrt(c.force)*smooth(0,.10f,share)*smooth(1,.15f,share),lerp(.32f,.40f,share),rng);
        });
        each(double(high ? 120 : 40)/double(size),.8f*size,seed+77,[&](const Mark& m,float age,Rng& rng,std::int64_t) {
            Cast c=bow(m,side);
            const float lead=rng.range(.35f,1.3f),life=std::min(2*c.launch.z*lead/Gravity,size*rng.range(.4f,.8f));
            if (age>=life || c.force<.05f) return;
            c.launch={m.velocity*(Carry+rng.range(-.1f,.12f))+(c.launch.xy()-m.velocity*Carry)*(lead*rng.range(.7f,1.2f)),c.launch.z};
            c.from+=V3{m.ahead*(rng.range(-.13f,.13f)*length),0};
            const V3 p=flown(c,lead,age),ray=p-eye.origin;
            const float depth=dot(ray,eye.x);
            const float light=c.force*smooth(0,.1f,age)*smooth(life,.6f*life,age)*smooth(.7f,2,depth)*smooth(90,45,depth)*rng.range(.12f,.5f)*len(lit(p))*clear(p);
            if (light>.01f) streak(g,p,ray,{c.launch.xy(),c.launch.z*lead-Gravity*age},std::min(13.f,depth),light,0xe6f3ff);
        });
    }

    // The screws of a racer run half out of the water and throw it high up behind her. So does the jet of a jet ski, and
    // everything that burns nitro, from a standstill too.
    {
        const auto tail=[&](const Mark& m) {
            const Hull& h=hullOf(m);
            const float pace=std::max(0.f,dot(m.velocity,m.ahead)),share=pace/h.top;
            const float push=sat(m.power)*smooth(.25f,.7f,share)*touch(m);
            const float eager=h.kind==Craftwork::Race ? (h.ride==Ride::Foil ? .35f : 1.f) : h.drive==Drive::Jet && h.bow<3 ? .85f : h.plane>0 ? .55f*smooth(16,30,h.top) : 0.f;
            const float up=h.kind==Craftwork::Race ? 3.2f+.2f*pace : (4.4f+.15f*pace)*std::sqrt(girth(h));
            return V2{std::max(screwed(h) ? push*eager : 0.f,.85f*m.boost*touch(m)),up*(1+.35f*m.boost)};
        };
        const double rate=high ? 72 : 28;
        const float highest=1.35f*(hull.kind==Craftwork::Race ? 3.2f+.26f*hull.top : (4.4f+.19f*hull.top)*std::sqrt(size)); // With nitro.
        each(rate,.25f+2*highest/Gravity,0x7001u,[&](const Mark& m,float age,Rng& rng,std::int64_t) {
            const V2 power=tail(m);
            if (power.x<.03f) return;
            const Hull& h=hullOf(m);
            const V2 across=right(m.ahead);
            const float lead=lerp(.34f,1.f,std::sqrt(rng.value())),up=power.y*std::sqrt(power.x)*lead,life=2*up/Gravity+.25f,share=age/life;
            if (share>=1) return;
            const float board=rng.value()<.5f ? -1.f : 1.f;
            Cast c;
            c.from=V3{m.p.xy()+m.ahead*(h.screw.x-.25f*size)+across*(std::max(h.screw.y,.3f*h.halfBeam)*board+rng.range(-.12f,.12f)*h.halfBeam),m.level-.05f*size};
            c.launch={m.velocity*lerp(.72f,.60f,lead)+across*(up*board*rng.range(.06f,.36f)),up}; // Two plumes lean apart and leave her in view.
            V3 p=flown(c,1,age,.25f);
            p+=Breeze*(.35f*age*age);
            const float radius=(.11f*size+(.30f+.10f*up)*std::pow(age,.8f))*rng.range(.7f,1.25f);
            const V3 past{c.launch.xy()-m.velocity,c.launch.z-Gravity*age}; // The way the next one lies.
            puff(p,past*(.9f/float(rate)),radius,sat(.6f+1.5f*share),.60f*std::sqrt(power.x)*smooth(0,.04f,age)*smooth(.9f,.15f,share),lerp(.32f,.46f,share),rng,.4f);
        });
        // Behind the screws the water boils, ahead of them when she goes astern.
        if (screwed(hull)) each(high ? 26 : 13,1.9f,0x3c05u,[&](const Mark& m,float age,Rng& rng,std::int64_t) {
            const Hull& h=hullOf(m);
            const float force=std::abs(m.power)*touch(m)*(1-.55f*smooth(.4f,.9f,len(m.velocity)/h.top));
            const float life=rng.range(.35f,.6f)*(1+.9f*girth(h)),share=age/life;
            if (force<.04f || share>=1) return;
            const V2 across=right(m.ahead);
            const float flow=(m.power>0 ? -1.f : 1.f)*(1.2f+1.7f*size)*std::sqrt(force);
            // Going astern it is pushed forward and comes up along both her sides.
            const float board=rng.value()<.5f ? -1.f : 1.f;
            const float lane=m.power>0 ? h.screw.y*board+rng.range(-.34f,.34f)*h.halfBeam : board*h.halfBeam*rng.range(.75f,1.2f);
            const V2 q=m.p.xy()+m.ahead*(m.power>0 ? std::min(h.screw.x,-.92f*h.stern) : -h.stern*rng.range(.72f,1.06f))+across*lane+(m.velocity*.25f+m.ahead*flow+across*(.25f*lane))*(age/(1+age));
            const float radius=size*(.16f+.34f*std::sqrt(share))*rng.range(.7f,1.2f);
            const float hump=.55f*size*force*std::sin(Pi*std::min(1.f,1.25f*share));
            puff({q,at(q).z+hump-.15f*radius},V3{m.ahead*(.35f*radius),0},radius,sat(.62f+.5f*share),.62f*std::sqrt(force)*smooth(0,.12f,share)*smooth(1,.3f,share),lerp(.42f,.60f,share),rng);
        });
    }

    // Fine mist stays in the air behind her and drifts off with the wind. A hovercraft stands in it.
    each(high ? 9 : 5,2.8f,0x115bu,[&](const Mark& m,float age,Rng& rng,std::int64_t k) {
        const Hull& h=hullOf(m);
        const float pace=len(m.velocity),girded=girth(h);
        V3 p;
        float force;
        if (h.ride==Ride::Hover) {
            const V2 d=dir(Tau*rng.value());
            force=2.1f*sat(1.2f*std::abs(m.power)+2*pace/h.top)*touch(m);
            p=V3{m.p.xy()+m.ahead*(d.x*lerp(h.stern,h.bow,.5f+.5f*d.x))+right(m.ahead)*(d.y*h.halfBeam),m.level}
             +V3{(m.ahead*d.x+right(m.ahead)*d.y)*(3.2f*age/(1+age))+m.velocity*(.3f*age/(1+age)),.35f*girded+.5f*age};
        } else {
            const Cast c=bow(m,k%2 ? 1.f : -1.f);
            const float up=c.launch.z*rng.range(.5f,.9f),rest=std::min(age,.9f*up/Gravity);
            force=c.force*smooth(.7f,1.7f,pace/(h.plane>0 ? h.plane : h.top));
            p=c.from+V3{c.launch.xy()*(rng.range(.5f,1.f)*age/(1+1.6f*age)),up*rest-.5f*Gravity*rest*rest-.12f*(age-rest)};
        }
        const float radius=girded*(.45f+.95f*std::sqrt(age))*rng.range(.8f,1.2f);
        puff(p+Breeze*(.9f*age),V3{m.velocity*.02f,0},radius,1,.15f*force*smooth(0,.3f,age)*smooth(2.8f,.9f,age),.35f,rng,.3f);
    });

    // Where she comes down, a crown stands up around her.
    for (const Landing& hit : landings) {
        const float age=float(moment-hit.time);
        if (age<=0) continue;
        const Hull& h=night::hullOf(Vessel(hit.hull));
        const float girded=girth(h),half=.5f*(h.bow+h.stern);
        if (age>1.5f*girded+.3f) continue;
        const float force=smooth(1.f,6.5f,hit.speed);
        const float up=girded*std::min(1.5f+.62f*hit.speed,6.2f)*(h.ride==Ride::Displace ? .7f : 1.f);
        const V2 across=right(hit.ahead),middle=hit.p.xy()+hit.ahead*(.5f*(h.bow-h.stern)-.12f*half);
        const auto cast=[&](V2 d,float lead) {
            // Most of it goes out to the sides.
            const float wide=lerp(.42f,1.f,std::abs(d.y));
            const V2 out2=hit.ahead*(.35f*d.x)+across*d.y;
            return Cast{V3{middle+hit.ahead*(.62f*half*d.x)+across*(.88f*h.halfBeam*d.y),hit.p.z-.5f*h.draft},
                        V3{hit.velocity*.42f+out2*(.95f*up*wide*lead),up*wide*lead},force*smooth(.2f,.65f,std::abs(d.y))}; // She would run through what stood up ahead of her.
        };
        const int sectors=high ? 28 : 14;
        constexpr int rings=4;
        const auto first=std::uint32_t(out.vertices.size());
        for (int i=0;i<=sectors;++i) {
            const V2 d=i==sectors ? V2{1,0} : dir(Tau*float(i)/float(sectors));
            const float jag=Rng{mixBits(std::uint32_t(i%sectors)+std::uint32_t(std::int64_t(hit.time*120)))}.range(.78f,1.1f);
            const float life=2*cast(d,1).launch.z/Gravity,share=sat(age/life);
            for (int j=0;j<rings;++j) {
                const float edge=float(j)/(rings-1);
                Cast c=cast(d,jag);
                c.launch={hit.velocity*.42f+(c.launch.xy()-hit.velocity*.42f)*lerp(.35f,1.f,edge),c.launch.z};
                const V3 p=flown(c,edge,age);
                g.mesh.vertices.push_back({p,Up,grain(c.from.xy()+(hit.ahead*d.x+across*d.y)*(edge*.12f*up),1.2f*girded),
                    froth(milky(lit(p),sat(.45f+.3f*edge+share)),.74f*clear(p)*smooth(0,.05f,age),.48f,c.force*(.9f-.88f*edge*edge)*lerp(.8f,1.f,jag)*smooth(.85f,.08f,share))});
            }
            if (i && share<1) for (std::uint32_t j=0;j+1<rings;++j) {
                const std::uint32_t a=first+std::uint32_t(i-1)*rings+j,b=a+rings;
                out.indices.insert(out.indices.end(),{a,b+1,a+1,a,b,b+1});
            }
        }
        const int drops=int((high ? 120.f : 44.f)*lerp(.35f,1.f,force));
        for (int i=0;i<drops;++i) {
            Rng rng{mixBits(std::uint32_t(i)*131u+std::uint32_t(std::int64_t(hit.time*120)))};
            const V2 d=dir(float(i)*2.39996f);
            const float lead=rng.range(.3f,1.15f),late=age-rng.range(0,.10f);
            const Cast c=cast(d,lead);
            const float life=2*c.launch.z/Gravity+.15f,share=late/life;
            if (late<=0 || share>=1 || c.force<.02f) continue;
            const V3 p=flown(c,1,late);
            const V3 speed{c.launch.xy(),c.launch.z-Gravity*late};
            if (i%3==0) {
                const V3 ray=p-eye.origin;
                const float depth=dot(ray,eye.x),light=c.force*smooth(1,.6f,share)*smooth(.7f,2,depth)*smooth(110,60,depth)*rng.range(.3f,1.f)*len(lit(p));
                if (light>.01f) streak(g,p,ray,speed,std::min(13.f,depth),light,0xe6f3ff);
            }
            const float radius=girded*(.09f+.40f*std::sqrt(share))*rng.range(.7f,1.3f);
            puff(p,speed*.045f,radius,sat(.55f+share),.52f*std::sqrt(c.force)*smooth(0,.06f,late)*smooth(1,.25f,share),lerp(.42f,.60f,share),rng,.4f);
        }
    }
    puffs(g,eye,cloud);
}

} // namespace night

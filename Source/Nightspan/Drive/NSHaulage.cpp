#include "NSPanels.h"
#include <mutex>

namespace night {
namespace {
constexpr float Quarter=.5f*Pi;
// The two colors of an operator. Every vehicle brings its own when it takes a place.
constexpr Mat First{0xffffff,.30f,.10f,0,Surface::Paint}, Second{0xfefefe,.30f,.10f,0,Surface::Paint}, Fold{0xfdfdfd,.45f,.10f,0,Surface::Paint}, Cover{0xffffff,.78f};
constexpr Mat Alloy=steel(0x9aa1a5,.42f), Frame{0x24282b,.66f,.25f}, Tire=rubber(0x1c1d1f);
constexpr Mat Mirror{0xa9b4ba,.09f,.60f,0,Surface::Glass}, StopLens{0x7d130f,.20f,.05f,.05f}, TurnLens{0x9a5712,.22f,.05f};

// A tall body with upright walls, round corners at both ends and a rolled edge between its walls and its roof.
// S runs along the plan from the middle of the nose over the right side to the middle of the tail.
struct Shell {
    float nose,tail,half,low,high;
    float fore,aft,roll;   // Radii of the corners in plan and of the edge of the roof.
    float turn=0;          // The nose bows until it has this angle, then its corner starts.
    V2 lean{};             // How far the top of the nose and of the tail leans in.
    float from=0,narrow=0; // Above this height they lean, and the sides lean in this far.

    float flat() const {return half-fore+fore*std::sin(turn);}
    float hub() const {return nose-.5f*flat()*std::tan(turn)-fore*std::cos(turn);}
    float side() const {return flat()+fore*(Quarter-turn);}
    float at(float x) const {return side()+hub()-x;} // A point on the side.
    float back() const {return at(tail+aft);}
    float end() const {return back()+Quarter*aft+half-aft;}
    float shoulder() const {return high-roll;}
    float rim() const {return shoulder()+Quarter*roll;} // Height turns into a way along the roof's edge.
    V3 point(float s,float t) const {
        if (s<0 || s>end()) {
            V3 p=point(s<0 ? -s : 2*end()-s,t);
            p.y=-p.y;
            return p;
        }
        V2 p,n;
        if (s<flat()) {
            const float k=std::tan(turn)/flat();
            p={nose-.5f*k*s*s,s};
            n=unit(V2{1,k*s});
        } else if (s<side()) {
            n=dir(turn+(s-flat())/fore);
            p=V2{hub(),half-fore}+n*fore;
        } else if (s<back()) {
            n={0,1};
            p={hub()+side()-s,half};
        } else if (s<back()+Quarter*aft) {
            n=dir(Quarter+(s-back())/aft);
            p=V2{tail+aft,half-aft}+n*aft;
        } else {
            n={-1,0};
            p={tail,end()-s};
        }
        const float a=clamp((t-shoulder())/roll,0,Quarter), z=a>0 ? shoulder()+roll*std::sin(a) : t, rise=sat((z-from)/(high-from));
        p-=n*(roll*(1-std::cos(a))+narrow*rise);
        p.x+=rise*(lean.y*std::max(0.f,-n.x)-lean.x*std::max(0.f,n.x));
        return {p,z};
    }
    V3 normal(float s,float t) const {
        constexpr float e=.003f;
        return unit(cross(point(s+e,t)-point(s-e,t),point(s,t+e)-point(s,t-e)));
    }
};

struct Axle {float x,z,arch;}; // Its station, the height of the hub and the radius of the opening above it.

// Lines around a shell at the given stations, along both ends, and close together over the wheels.
std::vector<Column> columns(const Shell& b,std::vector<float> at,std::span<const Axle> axles,int round) {
    const int across=round>2 ? 4 : 2;
    for (int i=0;i<=across;++i) at.push_back(b.flat()*float(i)/float(across));
    for (int i=0;i<=round;++i) {
        at.push_back(lerp(b.flat(),b.side(),float(i)/float(round)));
        at.push_back(lerp(b.back(),b.back()+Quarter*b.aft,float(i)/float(round)));
    }
    at.push_back(b.end());
    for (const Axle& w:axles) {
        const float first=std::asin(clamp((b.low-w.z)/w.arch,-1,1));
        const int parts=round>2 ? 12 : 6;
        for (int i=0;i<=parts;++i) at.push_back(b.at(w.x+w.arch*std::cos(lerp(first,Pi-first,float(i)/float(parts)))));
    }
    std::sort(at.begin(),at.end());
    std::vector<Column> result;
    for (float s:at) {
        if (s<0 || s>b.end()+.001f || (!result.empty() && s-result.back().s<.0008f)) continue;
        float low=0;
        const V3 p=b.point(s,b.low);
        if (p.y>b.half-.1f) for (const Axle& w:axles)
            if (const float d=std::abs(p.x-w.x); d<w.arch) low=std::max(low,w.z+std::sqrt(w.arch*w.arch-d*d));
        result.push_back({s,low});
    }
    return result;
}

// Calls the painter for the right half and for the left one, which it turns over.
template<class Paint>
void halves(Geo g,Paint paint) {
    for (float side:{1.f,-1.f}) {
        Mesh mesh;
        paint(Geo{mesh},side);
        if (side<0) {
            for (auto& v:mesh.vertices) {v.p.y=-v.p.y; v.n.y=-v.n.y;}
            for (std::size_t i=0;i<mesh.indices.size();i+=3) std::swap(mesh.indices[i+1],mesh.indices[i+2]);
        }
        g.mesh.append(mesh,g.frame);
    }
}

// The rows FROM to TO of a wall. Where the rows above stand on other lines, a narrow lip behind them closes the joint.
template<class Height,class Point,class Finish>
void band(Geo g,const Shell& b,std::span<const Column> lines,int from,int to,bool lip,Height height,Point point,Finish finish) {
    sheet(g,lines,to-from+lip,[&](const Column& c,int j) {return height(c,std::min(from+j,to))+(from+j>to ? .010f : 0);},[&](float s,float t) {
        const V3 p=point(s,t);
        return lip && t>height(Column{s,0},to)+.005f ? p-b.normal(s,t)*.005f : p;
    },[&](int i,int j) {
        const Mat* m=finish(i,std::min(from+j,to-1));
        return from+j>=to && m && m->surface==Surface::Pane ? nullptr : m;
    });
}

// The roof inside the rolled edge.
void lid(Geo g,const Shell& b,std::span<const Column> at,Mat m,float crown) {
    const float nose=b.nose-b.lean.x,tail=b.tail+b.lean.y, reach=std::min(b.half,.5f*(nose-tail)-.01f);
    for (std::size_t i=0;i<at.size();++i) {
        const V3 p=b.point(at[i].s,b.rim());
        const auto k=g.vertex(p,Up,{1,0},m);
        g.vertex({clamp(p.x,tail+reach,nose-reach),0,b.high+crown},Up,{1,0},m);
        if (!i) continue;
        g.face(k-2,k,k+1);
        g.face(k-2,k+1,k-1);
    }
}

// The dark lining above a wheel, on the right side. It has as many parts as the edge of the opening in COLUMNS.
void well(Geo g,float half,const Axle& w,float low,int parts) {
    const float first=std::asin(clamp((low-w.z)/w.arch,-1,1)), in=half-.46f;
    for (int i=0;i<parts;++i) {
        const V2 a=dir(lerp(first,Pi-first,float(i)/float(parts)))*w.arch,b=dir(lerp(first,Pi-first,float(i+1)/float(parts)))*w.arch;
        const V3 p{w.x+a.x,half-.004f,w.z+a.y},q{w.x+b.x,half-.004f,w.z+b.y}, hub{w.x,half,w.z};
        plate(g,p,q,{q.x,in,q.z},{p.x,in,p.z},hub,Hollow);
        plate(g,{p.x,in,p.z},{q.x,in,q.z},{q.x,in,low},{p.x,in,low},{w.x,9,w.z},Hollow);
    }
}

// A closed cover with one finish: a unit on a roof, a mirror, a fairing, a low body with its wheel arches.
void hood(Geo g,const Shell& b,Mat m,int round,std::span<const Axle> axles={}) {
    halves(g,[&](Geo h,float) {
        const auto at=columns(b,{},axles,round);
        const float heights[]{b.low,b.from>b.low ? std::min(b.from,b.shoulder()-.01f) : lerp(b.low,b.shoulder(),.5f),b.shoulder(),lerp(b.shoulder(),b.rim(),.5f),b.rim()};
        sheet(h,at,4,[&](const Column& c,int j) {return std::max(c.low,heights[j]);},[&](float s,float t) {return b.point(s,t);},[&](int,int) {return &m;});
        lid(h,b,at,m,0);
        for (const Axle& w:axles) well(h,b.half,w,b.low,round>2 ? 12 : 6);
    });
}

// The outer face of the tire stands at the origin, outboard is +Y.
enum class Hub {Steer,Drive,Trailer};
const Mesh& heavyWheel(Hub kind,int detail) {
    static std::array<std::array<Mesh,2>,3> wheels;
    static std::array<std::array<std::once_flag,2>,3> made;
    const std::size_t i=std::size_t(kind),k=std::size_t(std::min(detail,1));
    std::call_once(made[i][k],[&] {
        Geo g{wheels[i][k]};
        const float r=kind==Hub::Steer ? .48f : .50f, rim=.60f*r, wide=kind==Hub::Drive ? .58f : .34f;
        const Mat painted=steel(kind==Hub::Trailer ? 0x8b9093 : 0xa7adb0,.46f);
        const V2 back[]{{r,-wide},{.001f,-wide}}; // Seen below the other side of the vehicle.
        lathe(g,back,10,Tire);
        if (detail) {
            const V2 simple[]{{r,-.01f},{r,-wide}}, face[]{{rim,-.01f},{r,-.01f}}, disc[]{{.40f*rim,-.05f},{rim,-.01f}}, hub[]{{.001f,-.05f},{.40f*rim,-.05f}};
            lathe(g,simple,10,Tire);
            lathe(g,face,10,Tire);
            lathe(g,disc,10,steel(kind==Hub::Trailer ? 0x7c8184 : 0x90969a,.48f));
            lathe(g,hub,5,Frame);
            return;
        }
        const int sides=kind==Hub::Trailer ? 16 : 20;
        const V2 wall[]{{rim,-.022f},{lerp(rim,r,.35f),0},{r-.035f,-.004f},{r,-.040f}}, shoe[]{{r,-.040f},{r,-wide}};
        lathe(g,wall,sides,Tire);
        lathe(g,shoe,sides,Tire);
        const float deep=kind==Hub::Drive ? -.17f : -.055f;
        const V2 flange[]{{rim-.022f,-.012f},{rim+.002f,-.016f}}, barrel[]{{rim-.034f,deep},{rim-.022f,-.012f}}, dish[]{{.44f*rim,deep+.028f},{rim-.034f,deep}};
        lathe(g,flange,sides,painted);
        lathe(g,barrel,sides,painted);
        lathe(g,dish,sides,painted);
        const float cap=kind==Hub::Drive ? .010f : .022f;
        const V2 hub[]{{.001f,cap},{.20f*rim,cap-.004f},{.30f*rim,deep+.05f},{.44f*rim,deep+.028f}};
        lathe(g,hub,6,Frame);
        for (int j=0;j<8;++j) {
            // Hand holes, and the nuts between them and the hub.
            const auto at=[&](float angle,float radius,float y) {const V2 d=dir(angle); return V3{d.x*radius,y,d.y*radius};};
            const float a=Tau*float(j)/8, y=deep+.017f;
            plate(g,at(a-.13f,.70f*rim,y),at(a+.13f,.70f*rim,y),at(a+.12f,.85f*rim,y-.006f),at(a-.12f,.85f*rim,y-.006f),{0,9,0},Hollow);
            plate(g,at(a+.35f,.50f*rim,deep+.044f),at(a+.43f,.50f*rim,deep+.044f),at(a+.43f,.57f*rim,deep+.040f),at(a+.35f,.57f*rim,deep+.040f),{0,9,0},Bright);
        }
    });
    return wheels[i][k];
}
void axle(Geo g,float x,float z,float half,Hub kind,int detail) {
    if (detail>1) {
        // Flat on the wall, which has no opening here.
        for (float s:{1.f,-1.f}) for (const auto& [r,out,m]:{std::tuple{z,.040f,Tire},std::tuple{.6f*z,.055f,steel(0x90969a,.48f)}}) {
            const auto first=std::uint32_t(g.mesh.vertices.size());
            for (std::uint32_t k=0;k<8;++k) {
                const V2 d=dir(Tau*(float(k)+.5f)/8)*r;
                g.vertex({x+s*d.x,s*(half+out),z+d.y},{0,s,0},{},m);
                if (k>1) g.face(first,first+k-1,first+k);
            }
        }
        return;
    }
    Mesh wheel=heavyWheel(kind,detail);
    for (auto& v:wheel.vertices) v.p*=z/(kind==Hub::Steer ? .48f : .50f); // It stands on the road, whatever its size.
    for (float s:{1.f,-1.f}) g.mesh.append(wheel,g.local({x,s*half,z},s>0 ? 0 : Pi).frame);
    if (!detail) g.tube({x,.5f-half,z},{x,half-.5f,z},.08f,Frame,6,false);
}

// A lamp glass in its ring, on a wall that looks along OUT.
void roundLamp(Geo g,V3 p,V3 out,float r,Mat lens,int detail) {
    const Geo at=g.local(p,std::atan2(-out.x,out.y));
    if (detail) {
        const float e=.88f*r;
        plate(at,{-e,.01f,-e},{e,.01f,-e},{e,.01f,e},{-e,.01f,e},{0,9,0},lens);
        return;
    }
    const V2 ring[]{{.84f*r,.014f},{r,-.006f}}, dome[]{{.001f,.020f},{.85f*r,.006f}};
    lathe(at,ring,8,Bright);
    lathe(at,dome,8,lens);
}

// Road film: thick at the sills and on the tail, thin on the roof. U keeps the share of clean paint.
void film(Mesh& mesh,float low,float tail) {
    for (auto& v:mesh.vertices) {
        const float behind=v.p.x<tail+.12f ? .20f*(1-smooth(low+1.2f,low+3,v.p.z)) : 0;
        v.uv={1-clamp(.46f*(1-smooth(low,low+1.1f,v.p.z))+behind+(v.n.z>.8f ? .22f : .04f),0,1),0};
    }
}
void stamp(Geo g,const Mesh& mesh,RGB first,RGB second,float wear) {
    const auto start=g.mesh.vertices.size();
    g.mesh.append(mesh,g.frame);
    for (auto& v:std::span(g.mesh.vertices).subspan(start)) {
        const bool cloth=v.mat.color==Cover.color && v.mat.surface==Surface::Plain;
        if (!cloth && v.mat.surface!=Surface::Paint) continue;
        const float clean=1-wear*(1-v.uv.x)*(v.mat.color==Gap.color ? .3f : 1.f);
        if (v.mat.color==First.color) v.mat.color=first;
        else if (v.mat.color==Second.color) v.mat.color=second;
        else if (v.mat.color==Fold.color) v.mat.color=tint(first,.6f);
        else if (v.mat.color==Gap.color) v.mat.color=mixColor(first,Gap.color,.6f);
        v.mat.color=mixColor(0x6d665b,v.mat.color,clean);
        v.mat.rough=lerp(.8f,v.mat.rough,clean);
        v.mat.metal*=clean;
    }
}

// A mark on a side wall: a reflector, a strip of tape, a small lamp.
void mark(Geo g,V3 p,V2 size,Mat m) {
    const float x=.5f*size.x,z=.5f*size.y;
    plate(g,p+V3{-x,0,-z},p+V3{x,0,-z},p+V3{x,0,z},p+V3{-x,0,z},p+V3{0,p.y,0},m);
}

struct Row {float side,nose; const Mat* skin; const Mat* front;}; // Starts at these heights. A null is left to the painter.

// Two seats side by side, or one, that look ahead.
void bench(Geo g,V3 p,float wide,Mat cloth,Mat rail) {
    g.box(p+V3{0,0,.40f},{.42f,wide,.10f},cloth);
    g.box(p+V3{-.24f,0,.74f},{.07f,wide,.72f},cloth);
    const auto grip=[&](float side,float up) {return p+V3{-.24f,side*.44f*wide,1.11f+up};};
    plate(g,grip(-1,0),grip(1,0),grip(1,.035f),grip(-1,.035f),p+V3{9,0,1},rail);
}

constexpr float BusLength=8.2f, BusHalf=1.25f;
constexpr Axle BusAxles[]{{-1.70f,.48f,.57f},{-6.40f,.48f,.57f}};

// White enamel takes the colors of the line. The doors are on the right.
Mesh coach(bool tall,bool lights,int detail) {
    Mesh mesh;
    Geo g{mesh};
    const float high=tall ? 4.18f : 2.90f, head=tall ? 2.14f : 2.36f;
    const Shell b{.nose=0,.tail=-BusLength,.half=BusHalf,.low=.30f,.high=high,.fore=.36f,.aft=.27f,.roll=.20f,.turn=.15f,.lean={tall ? .20f : .14f,.05f},.from=1,.narrow=.03f};
    const auto inside=[&](RGB color,float rough=.7f) {return Mat{color,rough,0,lights ? .20f : .015f};};
    const Mat pane=detail>1 ? Mat{0x22333f,.16f,.04f,lights ? .25f : .05f,Surface::Glass} : clear(120);
    // Every row starts at one height along the sides and at another across the nose.
    std::vector<Row> rows;
    if (!detail) rows={
        {.30f,.30f,&First,&Plastic},{.60f,.60f,&Gap,&Gap},{.608f,.608f,&First,&First},{1.02f,.88f,&Second,&First},{1.07f,.92f,&First,&First},
        {1.255f,.955f,&Black,&Black},{1.28f,.98f,nullptr,nullptr},{head-.022f,head+.01f,&Black,&Black},{head,head+.03f,&Second,&Black}};
    else rows={{.30f,.30f,&First,&Plastic},{.62f,.62f,&First,&First},{1.27f,.96f,nullptr,nullptr},{head,head,&Second,&Black}};
    if (tall) {
        rows.push_back({2.62f,2.60f,&Second,&First});
        if (!detail) rows.push_back({2.775f,2.695f,&Black,&Black});
        rows.push_back({2.80f,2.72f,nullptr,nullptr});
        if (!detail) rows.push_back({3.698f,3.768f,&Black,&Black});
        rows.push_back({3.72f,3.79f,&Second,&Second});
    } else rows.push_back({2.67f,2.655f,&Second,&Second});
    for (int i=0,parts=detail ? 1 : 3;i<=parts;++i) rows.push_back({lerp(b.shoulder(),b.rim(),float(i)/float(parts)),0,&Second,&Second});
    for (auto& r:rows) if (r.side>=b.shoulder()) r.nose=r.side;

    constexpr float posts[]{-.38f,-1.13f,-2.40f,-3.58f,-4.96f,-6.28f,-7.76f}; // Middles of the pillars.
    const float pillar=lerp(b.flat(),b.side(),.50f), rear=b.back()+.4f*b.aft;
    const auto door=[&](int span,float side) {return side>0 && (span==0 || span==3);};
    // Openings for the wheels and gaps between the panels end below the windows, pillars start there.
    const int waist=detail ? detail>1 ? 0 : 2 : 5;
    halves(g,[&](Geo h,float side) {
        std::vector<float> at{pillar,pillar+.07f,rear,rear+.05f},low;
        if (detail>1) at.insert(at.end(),{b.at(posts[0]),b.at(posts[6]),b.end()-.88f});
        else {
            if (!detail && side>0) for (float x:{-.755f,-4.27f}) for (float d:{-.025f,.025f}) at.push_back(b.at(x+d));
            low=at;
            if (!detail) for (float x:{-2.40f,-3.58f,-4.96f,-7.30f}) for (float d:{-.005f,.005f}) low.push_back(b.at(x+d));
            if (side>0) for (int k:{0,1,3,4}) for (float d:{-.04f,.04f}) low.push_back(b.at(posts[k]+d));
            for (float x:posts) for (float d:{-.04f,.04f}) at.push_back(b.at(x+d));
            at.push_back(b.end()-.86f);
            if (!detail) at.push_back(b.end()-.90f);
        }
        const int round=detail ? detail==2 ? 1 : 2 : 5;
        const auto upper=columns(b,at,{},round);
        const auto lower=waist ? columns(b,low,BusAxles,round) : upper;
        const auto finish=[&](const std::vector<Column>& lines,int i,int j) -> const Mat* {
            const float s=.5f*(lines[i].s+lines[i+1].s), x=b.hub()+b.side()-s;
            const Row& r=rows[std::size_t(j)];
            const bool glazed=!r.skin;
            if (s<pillar) return r.front ? r.front : &pane;
            if (s>rear) {
                // The engine sits below the rear window.
                const float y=b.end()-s;
                if (r.skin==&Black) return y<.90f && r.side>1 ? &Black : &Second;
                return glazed ? y<.86f ? &pane : y<.90f ? &Black : &Second : r.skin;
            }
            const float post=detail>1 ? 0 : .04f;
            int span=-1;
            for (int k=0;k<6;++k) if (x<posts[k]-post && x>posts[k+1]+post) span=k;
            const bool leaf=detail<2 && span>=0 && door(span,side) && r.side<head-.03f;
            if (leaf) {
                const float seam=span ? -4.27f : -.755f;
                return (!detail && std::abs(x-seam)<.025f) || r.side<.6f ? &Black : &pane;
            }
            if (s<pillar+.07f && r.side<1.2f) return r.front; // The windshield reaches lower than the side windows.
            if (r.skin==&Black && x<posts[6]-post) return r.side>1.27f ? &Second : &First;
            if (glazed) return span>=0 ? &pane : x<posts[6]-post ? &Second : &Black;
            // Panels end below the pillars.
            if (!detail && r.side<1.2f) for (float cut:{-2.40f,-3.58f,-4.96f,-7.30f}) if (std::abs(x-cut)<.005f) return &Gap;
            return r.skin;
        };
        const auto height=[&](const Column& c,int j) {
            const Row& r=rows[std::size_t(j)];
            return std::max(c.low,c.s<pillar+.01f ? r.nose : r.side);
        };
        const auto point=[&](float s,float t) {return b.point(s,t);};
        if (waist) band(h,b,lower,0,waist,true,height,point,[&](int i,int j) {return finish(lower,i,j);});
        band(h,b,upper,waist,int(rows.size())-1,false,height,point,[&](int i,int j) {return finish(upper,i,j);});
        lid(h,b,upper,Second,.02f);
        if (detail<2) for (const Axle& w:BusAxles) well(h,BusHalf,w,b.low,detail ? 6 : 12);
    });
    plate(g,{-.3f,-1.2f,.33f},{-.3f,1.2f,.33f},{-8.f,1.2f,.33f},{-8.f,-1.2f,.33f},{-4,0,-9},Hollow);
    if (detail==2) {
        for (const Axle& w:BusAxles) {
            g.box({w.x,0,.30f},{.80f,2.3f,.60f},Tire);
            axle(g,w.x,w.z,BusHalf-.03f,Hub::Drive,detail);
        }
        if (!tall) plate(g,{-2.7f,-.5f,2.94f},{-2.7f,.5f,2.94f},{-3.9f,.5f,2.94f},{-3.9f,-.5f,2.94f},{-3,0,9},Hollow);
        film(mesh,.3f,b.tail);
        return mesh;
    }
    for (const Axle& w:BusAxles) axle(g,w.x,w.z,BusHalf-.03f,w.x<-3 ? Hub::Drive : Hub::Steer,detail);
    // Lamps: two round ones in front, and a row of three behind.
    for (float s:{1.f,-1.f}) {
        const auto lamp=[&](float along,float z,float r,Mat lens) {
            V3 p=b.point(along,z),n=b.normal(along,z);
            p.y*=s; n.y*=s;
            roundLamp(g,p,n,r,lens,detail);
        };
        lamp(.80f,.745f,.085f,Mirror);
        lamp(.60f,.745f,.075f,Mirror);
        lamp(.955f,.745f,.045f,TurnLens);
        const float edge=b.end()-1.05f;
        lamp(edge,1.44f,.072f,TurnLens);
        lamp(edge,1.26f,.072f,StopLens);
        lamp(edge,1.08f,.072f,StopLens);
        lamp(edge,.90f,.055f,Mirror);
        // Mirrors hang from arms like ears.
        const V3 root=b.point(pillar,head+.02f), hand{.16f,1.30f,head-.12f};
        const auto sided=[&](V3 p) {return V3{p.x,s*p.y,p.z};};
        g.beam(sided(root),sided(hand+V3{0,0,.10f}),.035f,.035f,Plastic);
        const Shell shell{.nose=hand.x+.055f,.tail=hand.x-.045f,.half=.105f,.low=hand.z-.36f,.high=hand.z+.06f,.fore=.045f,.aft=.035f,.roll=.03f};
        if (detail) g.box({.5f*(shell.nose+shell.tail),s*hand.y,.5f*(shell.low+shell.high)},{shell.nose-shell.tail,2*shell.half,shell.high-shell.low},Plastic);
        else hood(g.local({0,s*hand.y,0}),shell,Plastic,1);
        plate(g,{shell.tail-.002f,s*hand.y-.085f,shell.low+.03f},{shell.tail-.002f,s*hand.y+.085f,shell.low+.03f},{shell.tail-.002f,s*hand.y+.085f,shell.high-.04f},{shell.tail-.002f,s*hand.y-.085f,shell.high-.04f},{-9,s*hand.y,hand.z},Mirror);
    }
    // The grille of the engine, with its louvres.
    const float tail=b.tail-.012f;
    plate(g,{tail,-.78f,.66f},{tail,.78f,.66f},{tail,.78f,1.04f},{tail,-.78f,1.04f},{-20,0,1},Hollow);
    for (int i=0;i<6;++i) {
        const float z=.69f+.064f*float(i);
        plate(g,{tail-.004f,-.77f,z+.012f},{tail-.004f,.77f,z+.012f},{tail-.020f,.77f,z-.012f},{tail-.020f,-.77f,z-.012f},{-20,0,1},Plastic);
    }
    g.box({b.tail-.03f,0,.44f},{.10f,2.2f,.20f},Plastic);

    // Wipers rest across the foot of the windshield.
    if (!detail) for (float y:{-.72f,.10f}) {
        const auto on=[&](float across,float z) {const float s=std::abs(across); V3 p=b.point(s,z)+b.normal(s,z)*.022f; p.y=across; return p;};
        g.beam(on(y,.96f),on(y+.30f,1.13f),.018f,.014f,Black);
        g.beam(on(y-.05f,1.04f),on(y+.62f,1.22f),.022f,.012f,Black);
    }
    for (float s:{1.f,-1.f}) for (float x:{-2.9f,-5.3f,-7.5f}) mark(g,{x,s*(BusHalf+.006f),.80f},{.10f,.045f},TurnLens);
    if (tall) g.beam({-.16f,-1.05f,3.02f},{-.16f,1.05f,3.02f},.03f,.03f,steel(0xb9c0c4)); // In front of the first row upstairs.
    else {
        // The cooler and the batteries on the roof.
        hood(g,{.nose=-2.3f,.tail=-4.3f,.half=.86f,.low=2.86f,.high=3.05f,.fore=.16f,.aft=.12f,.roll=.07f,.lean={.10f,.04f},.from=2.87f},Second,detail ? 1 : 3);
        hood(g,{.nose=-5.0f,.tail=-7.2f,.half=.80f,.low=2.86f,.high=3.03f,.fore=.10f,.aft=.10f,.roll=.05f},Second,detail ? 1 : 2);
        plate(g,{-2.7f,-.5f,3.054f},{-2.7f,.5f,3.054f},{-3.9f,.5f,3.054f},{-3.9f,-.5f,3.054f},{-3,0,9},Hollow);
    }

    // What one sees through the glass: a low floor that rises over the rear axle, seats, poles and the driver's place.
    const Mat cloth=inside(0x31566b,.9f), rail=inside(0xc79a24,.4f), floor=inside(0x43474a), wall=inside(0x8d9291);
    const float in=BusHalf-.05f;
    const auto room=[&](float z,float top,float first,int seats,bool cab) {
        const float step=cab ? .24f : 0;
        plate(g,{-.35f,-in,z},{-.35f,in,z},{-5.0f,in,z},{-5.0f,-in,z},{-3,0,99},floor);
        plate(g,{-5.0f,-in,z+step},{-5.0f,in,z+step},{-7.85f,in,z+step},{-7.85f,-in,z+step},{-6,0,99},floor);
        if (step>0) plate(g,{-5.0f,-in,z},{-5.0f,in,z},{-5.0f,in,z+step},{-5.0f,-in,z+step},{9,0,z},floor);
        const Mat above=inside(0xbfc3bf);
        plate(g,{-.60f,-in,top},{-.60f,in,top},{-7.80f,in,top},{-7.80f,-in,top},{-4,0,-9},above);
        plate(g,{-.30f,-.85f,top},{-.30f,.85f,top},{-.60f,in,top},{-.60f,-in,top},{-1,0,-9},above); // Clear of the round corners.
        for (float s:{1.f,-1.f}) {
            const auto side=[&](float from,float to,float low,float high) {plate(g,{from,s*in,low},{to,s*in,low},{to,s*in,high},{from,s*in,high},{from,0,low},wall);};
            if (!cab) side(-.55f,-7.75f,z,z+.46f);
            else for (const V2 part:{V2{-1.17f,-3.62f},V2{-3.62f,-4.92f},V2{-4.92f,-7.75f}}) {
                // Above the wheels, and beside them down to the floor.
                if (s>0 && part.x==-3.62f) continue;
                side(part.x,part.y,1.07f,1.27f);
                side(part.x==-1.17f ? -2.30f : part.x,part.y==-7.75f ? -5.80f : part.y,z,1.07f);
            }
            // Lamps along the ceiling.
            plate(g,{-.7f,s*.62f,top-.012f},{-.7f,s*.74f,top-.012f},{-7.7f,s*.74f,top-.012f},{-7.7f,s*.62f,top-.012f},{-4,0,-9},lights ? lit(0xffe4bd,2.2f) : Mat{0xd9dcd8,.4f});
        }
        plate(g,{-7.85f,-in,z},{-7.85f,in,z},{-7.85f,in,z+(cab ? .92f : .5f)},{-7.85f,-in,z+(cab ? .92f : .5f)},{9,0,z},wall);
        for (int i=0;i<seats;++i) for (float s:{1.f,-1.f}) {
            const float x=first-.80f*float(i);
            if (cab && s>0 && x<-3.2f && x>-5.0f) continue; // Room at the doors.
            // Behind glass a seat needs only its cushion, its back and the edge of the back at the window.
            const float low=x<-5 ? z+step : z, foot=low+.40f, head=low+1.10f, edge=s*1.15f, aisle=s*.29f;
            plate(g,{x-.21f,edge,low+.45f},{x+.21f,edge,low+.45f},{x+.21f,aisle,low+.45f},{x-.21f,aisle,low+.45f},{x,0,99},cloth);
            plate(g,{x-.20f,edge,foot},{x-.20f,aisle,foot},{x-.25f,aisle,head},{x-.25f,edge,head},{99,0,1},cloth);
            if (!detail) plate(g,{x-.20f,edge,foot},{x-.27f,edge,foot},{x-.33f,edge,head},{x-.25f,edge,head},{x,s*9,1},cloth);
            plate(g,{x-.25f,edge,head},{x-.25f,aisle,head},{x-.25f,aisle,head+.04f},{x-.25f,edge,head+.04f},{99,0,1},rail);
        }
        for (float x:{-3.5f,-5.05f}) for (float s:{1.f,-1.f}) g.tube({x,s*.28f,z},{x,s*.28f,top},.018f,rail,detail ? 3 : 5,false);
    };
    room(.37f,tall ? 2.18f : 2.62f,-2.30f,7,true);
    if (tall) {
        room(2.34f,3.96f,-1.15f,8,false);
        g.box({-4.15f,0,2.26f},{7.2f,2*in,.14f},inside(0x8d9291));
    }
    // The driver sits on the left, behind a screen.
    bench(g,{-.98f,-.68f,.50f},.52f,inside(0x202326,.9f),inside(0x202326));
    const Mat dash=inside(0x1b1e20);
    plate(g,{-.16f,-1.02f,.98f},{-.16f,1.02f,.98f},{-.46f,1.02f,1.04f},{-.46f,-1.02f,1.04f},{-.3f,0,9},dash);
    plate(g,{-.46f,-1.02f,1.04f},{-.46f,1.02f,1.04f},{-.46f,1.02f,.37f},{-.46f,-1.02f,.37f},{-9,0,1},dash);
    if (!detail) g.torus({-.58f,-.68f,1.12f},unit(V3{-.45f,0,1}),.21f,.015f,dash,14,4);
    g.box({-1.30f,-.72f,1.05f},{.04f,.90f,1.36f},inside(0x5b6163));
    film(mesh,.3f,b.tail);
    return mesh;
}

constexpr V2 Trailer{-9.f,4.6f}; // From its doors to its nose.
constexpr float TrailerLow=1.15f, TrailerHigh=3.95f, TrailerHalf=1.25f;

// Two doors with four bars, at the end of a box.
void doors(Geo g,float x,float half,float low,float high,Mat skin,int detail) {
    const float mid=.5f*(low+high), tall=high-low;
    for (float s:{1.f,-1.f}) {
        plate(g,{x-.012f,s*.012f,low+.05f},{x-.012f,s*(half-.05f),low+.05f},{x-.012f,s*(half-.05f),high-.05f},{x-.012f,s*.012f,high-.05f},{-99,0,mid},skin);
        for (float y:{.30f,.78f}) {
            if (detail) {
                plate(g,{x-.045f,s*y*half-.017f,low+.03f},{x-.045f,s*y*half+.017f,low+.03f},{x-.045f,s*y*half+.017f,high-.03f},{x-.045f,s*y*half-.017f,high-.03f},{-99,0,mid},Bright);
                continue;
            }
            g.tube({x-.045f,s*y*half,low+.03f},{x-.045f,s*y*half,high-.03f},.017f,Bright,6);
            for (float t:{.06f,.94f}) g.box({x-.03f,s*y*half,low+t*tall},{.05f,.10f,.06f},Alloy);
            g.beam({x-.06f,s*y*half,low+.36f*tall},{x-.06f,s*(y*half-.30f),low+.36f*tall},.03f,.03f,Alloy);
        }
        if (!detail) for (float t:{.12f,.5f,.88f}) g.box({x-.02f,s*(half-.05f),low+t*tall},{.03f,.16f,.07f},Alloy);
        g.box({x-.012f,s*(half-.02f),mid},{.05f,.05f,tall},Alloy);
    }
    for (float z:{low+.02f,high-.02f}) g.box({x-.012f,0,z},{.05f,2*half,.06f},Alloy);
    plate(g,{x-.014f,-.02f,low+.05f},{x-.014f,.02f,low+.05f},{x-.014f,.02f,high-.05f},{x-.014f,-.02f,high-.05f},{-99,0,mid},Hollow);
}

// Everything but the colors. White enamel or cloth takes the color of the haulier.
Mesh semi(Load load,int detail) {
    Mesh mesh;
    Geo g{mesh};
    if (load==Load::Tank) {
        // One profile from the front to the rear, turned around the trailer's length.
        const V2 hull[]{{.001f,4.40f},{.55f,4.32f},{.95f,4.10f},{1.12f,3.84f},{1.17f,3.50f},{1.17f,-8.05f},{1.12f,-8.38f},{.95f,-8.62f},{.55f,-8.82f},{.001f,-8.88f}};
        const Geo tank=g.local({0,0,2.36f},-Quarter);
        const int sides=detail ? detail>1 ? 12 : 16 : 32;
        lathe(tank,hull,sides,Mat{0xffffff,.24f,.45f,0,Surface::Paint});
        if (detail<2) for (int i=0;i<7;++i) {
            const float x=3.3f-1.85f*float(i);
            const V2 hoop[]{{1.166f,x+.05f},{1.188f,x},{1.166f,x-.05f}}, plain[]{{1.18f,x+.05f},{1.18f,x-.05f}};
            lathe(tank,detail ? std::span<const V2>(plain) : hoop,sides,Alloy);
        }
        if (detail<2) {
            // A walk on top with its hatches, and the hose trays below.
            g.box({-2.2f,0,3.55f},{9.6f,.52f,.05f},Frame);
            for (float x:{2.0f,-.8f,-3.6f,-6.4f}) g.tube({x,0,3.52f},{x,0,3.70f},.24f,Alloy,detail ? 6 : 12);
            for (float s:{1.f,-1.f}) {
                g.beam({2.7f,s*.34f,3.80f},{-7.1f,s*.34f,3.80f},.03f,.03f,Bright);
                if (!detail) for (int i=0;i<5;++i) g.beam({2.7f-2.45f*float(i),s*.34f,3.5f},{2.7f-2.45f*float(i),s*.34f,3.80f},.03f,.03f,Bright);
                g.tube({1.2f,s*1.02f,1.12f},{-4.2f,s*1.02f,1.12f},.11f,Alloy,detail ? 5 : 8);
                g.beam({-8.96f,s*.20f,1.1f},{-8.90f,s*.20f,3.7f},.035f,.035f,Bright);
            }
            if (!detail) for (int i=0;i<8;++i) g.beam({-8.95f,-.20f,1.3f+.29f*float(i)},{-8.95f,.20f,1.3f+.29f*float(i)},.028f,.028f,Bright);
            plate(g,{-8.93f,.42f,1.62f},{-8.93f,.82f,1.62f},{-8.93f,.82f,1.92f},{-8.93f,.42f,1.92f},{-99,0,2},{0xc8691d,.45f});
        }
    } else {
        const bool flat=load==Load::Flat, curtain=load==Load::Curtain;
        const Shell b=flat ? Shell{.nose=1.28f,.tail=-8.48f,.half=1.22f,.low=1.27f,.high=3.74f,.fore=.03f,.aft=.03f,.roll=.02f}
                           : Shell{.nose=Trailer.y,.tail=Trailer.x,.half=TrailerHalf,.low=TrailerLow,.high=TrailerHigh,.fore=load==Load::Cold ? .10f : .05f,.aft=.03f,.roll=.025f};
        const float foot=flat ? .13f : .12f, eave=b.shoulder()-(flat ? .11f : .09f);
        // Folds of a container's steel, or of a curtain that hangs between its rails.
        const float pitch=flat ? .278f : curtain ? .68f : 1.36f;
        std::vector<float> at;
        if (detail<2) for (int i=0;float(i)*pitch<b.nose-b.tail-.3f;++i) {
            const float x=b.nose-.16f-pitch*float(i);
            if (detail) {
                // From afar only the slopes of the folds count, for the light on them.
                if (flat || curtain) at.push_back(b.at(x-(flat ? .42f : .5f)*pitch));
                if (flat) at.push_back(b.at(x-.92f*pitch));
                if (curtain) for (float d:{-.024f,.024f}) at.push_back(b.at(x+d));
            } else if (flat) for (float t:{0.f,.34f,.5f,.84f}) at.push_back(b.at(x-t*pitch));
            else if (curtain) {for (float t:{.25f,.75f}) at.push_back(b.at(x-t*pitch)); for (float d:{-.024f,.024f}) at.push_back(b.at(x+d));}
            else for (float d:{-.006f,.006f}) at.push_back(b.at(x+d));
        }
        constexpr float step=.012f; // The folds of a container start and end within this height.
        std::vector<float> heights{b.low,b.low+foot,eave,b.shoulder(),b.rim()};
        if (flat && !detail) heights.insert(heights.begin()+2,{b.low+foot+step,eave-step});
        const int wall=heights.size()>5 ? 2 : 1; // The row between the rails.
        const auto fold=[&](float x) {
            const float t=(b.nose-.16f-x)/pitch, share=t-std::floor(t);
            if (curtain) return .012f*std::sin(Tau*t);
            return share<.34f ? 0.f : share<.5f ? -.036f*(share-.34f)/.16f : share<.84f ? -.036f : -.036f*(1-share)/.16f;
        };
        halves(g,[&](Geo h,float) {
            const auto lines=columns(b,at,{},detail ? 1 : 2), plain=columns(b,{},{},detail ? 1 : 2);
            const Mat skin=curtain ? Cover : First, rail=flat ? First : Alloy, strap{0x4b4e50,.8f};
            const auto height=[&](const Column&,int j) {return heights[std::size_t(j)];};
            const auto point=[&](float s,float t) {
                V3 p=b.point(s,t);
                if (detail<2 && (flat || curtain) && s>b.side() && s<b.back()) {
                    const float x=b.hub()+b.side()-s, between=detail ? 1 : curtain ? smooth(b.low+foot,b.low+.5f,t)*(1-smooth(eave-.3f,eave,t)) : std::min(sat((t-b.low-foot)*150),sat((eave-t)*150));
                    if (x<b.nose-.16f && x>b.tail+.16f) p.y+=fold(x)*between;
                }
                return p;
            };
            const auto finish=[&](const std::vector<Column>& on,int i,int j) {
                const float s=.5f*(on[i].s+on[i+1].s), x=b.hub()+b.side()-s;
                if (!j || j>=2*wall) return &rail;
                if (s>b.back()+.02f || s<b.side()) return &First;
                if (j!=wall) return &Fold;
                if (detail>(curtain ? 1 : 0) || flat) return &skin;
                const float t=(b.nose-.16f-x)/pitch, off=std::abs(t-std::round(t))*pitch;
                if (curtain) return off<.024f ? &strap : &skin;
                return off<.006f ? &Gap : &skin;
            };
            // Only the wall between the rails has folds or seams.
            const int top=int(heights.size())-1;
            band(h,b,plain,0,1,true,height,point,[&](int i,int j) {return finish(plain,i,j);});
            band(h,b,lines,1,2*wall,true,height,point,[&](int i,int j) {return finish(lines,i,j);});
            band(h,b,plain,2*wall,top,false,height,point,[&](int i,int j) {return finish(plain,i,j);});
            lid(h,b,plain,flat ? First : Second,.012f);
        });
        plate(g,{b.nose,-b.half,b.low},{b.nose,b.half,b.low},{b.tail,b.half,b.low},{b.tail,-b.half,b.low},{0,0,-99},Hollow);
        if (detail<2) {
            doors(g,b.tail,b.half,b.low,b.high,First,detail);
            if (flat) for (float s:{1.f,-1.f}) for (float x:{b.nose-.08f,b.tail+.08f}) for (float z:{b.low+.06f,b.high-.05f}) g.box({x,s*(b.half-.06f),z},{.18f,.15f,.13f},Frame);
            else for (float s:{1.f,-1.f}) for (int i=0;i<10;++i) mark(g,{3.9f-1.36f*float(i),s*(TrailerHalf+.006f),TrailerLow+.06f},{.30f,.045f},i%2 ? Mat{0xd9d5c6,.25f} : Mat{0x8f2018,.28f});
        }
        if (flat) {
            g.box({-2.2f,0,1.21f},{13.4f,2.46f,.12f},Mat{0x5f5142,.85f});
            g.box({4.46f,0,1.8f},{.08f,2.3f,1.2f},Alloy); // The headboard.
        }
        if (load==Load::Cold) {
            // The cooler hangs on the nose, clear of the tractor's cab.
            hood(g,{.nose=5.02f,.tail=4.58f,.half=.98f,.low=2.10f,.high=3.86f,.fore=.12f,.aft=.03f,.roll=.05f,.lean={.05f,0},.from=2.2f},Mat{0xe2e4e1,.35f,.05f,0,Surface::Paint},detail ? 1 : 3);
            if (!detail) for (int i=0;i<9;++i) g.box({5.02f,0,2.30f+.075f*float(i)},{.03f,1.5f,.03f},Hollow);
            else if (detail<2) plate(g,{5.024f,-.75f,2.28f},{5.024f,.75f,2.28f},{5.024f,.75f,2.92f},{5.024f,-.75f,2.92f},{99,0,2.6f},{0x8d8f8e,.6f});
        }
    }
    if (detail==2) {
        g.box({-6.4f,0,.60f},{3.2f,2.0f,1.0f},Tire);
        for (float x:{-7.6f,-6.4f,-5.2f}) axle(g,x,.5f,TrailerHalf-.02f,Hub::Trailer,detail);
        for (float s:{1.f,-1.f}) mark(g,{-1.75f,s*1.20f,.70f},{4.7f,.32f},steel(0x6f757a,.5f));
        if (load==Load::Tank) g.box({-2.2f,0,3.56f},{9.6f,.6f,.14f},Frame);
        film(mesh,TrailerLow,Trailer.x);
        return mesh;
    }
    // Two beams on three axles, a bumper with the lamps, and guards between the wheels.
    for (float s:{1.f,-1.f}) g.box({-2.3f,s*.5f,1.03f},{13.2f,.14f,.22f},Frame);
    for (float x:{-7.6f,-6.4f,-5.2f}) axle(g,x,.5f,TrailerHalf-.02f,Hub::Trailer,detail);
    g.box({-8.98f,0,.95f},{.12f,2.36f,.22f},Frame);
    g.box({-8.86f,0,.56f},{.10f,2.24f,.12f},Alloy);
    for (float s:{1.f,-1.f}) {
        g.box({-6.4f,s*1.08f,1.09f},{3.5f,.34f,.035f},Plastic);
        g.box({-8.32f,s*1.07f,.70f},{.03f,.36f,.62f},Hollow);
        g.box({1.7f,s*.72f,.72f},{.14f,.14f,.62f},Frame);
        for (int i=0;i<3;++i) roundLamp(g,{-9.045f,s*(1.04f-.17f*float(i)),.955f},{-1,0,0},.068f,i==1 ? TurnLens : StopLens,detail);
        for (float z:{.56f,.84f}) g.box({-1.75f,s*1.20f,z},{4.7f,.035f,.11f},Alloy);
        if (!detail) {
            for (float x:{-3.8f,-1.7f,.4f}) g.box({x,s*1.17f,.82f},{.07f,.05f,.62f},Frame);
            g.box({-8.86f,s*.62f,.76f},{.07f,.08f,.36f},Frame);
        }
        for (float x:{3.4f,.6f,-2.2f,-4.4f}) mark(g,{x,s*1.24f,1.08f},{.09f,.045f},TurnLens);
    }
    film(mesh,TrailerLow,Trailer.x);
    return mesh;
}

// The cab of a truck with a flat nose. A tractor also gets its beams, its rear wheels and the fairing that leads the air over the box.
constexpr Axle CabAxle{6.02f,.48f,.60f};
Mesh cab(bool coupled,int detail) {
    Mesh mesh;
    Geo g{mesh};
    const Shell b{.nose=7.34f,.tail=5.16f,.half=1.22f,.low=.42f,.high=3.28f,.fore=.30f,.aft=.15f,.roll=.12f,.turn=.13f,.lean={.24f,0},.from=1.80f,.narrow=.03f};
    const Mat pane=detail>1 ? Smoke : clear(110);
    std::vector<Row> rows;
    if (!detail) rows={{.42f,.42f,&First,&Plastic},{.98f,.94f,&Gap,&Gap},{.988f,.948f,&First,&First},{1.80f,1.84f,&First,&First},
        {1.885f,1.94f,&Black,&Black},{1.91f,1.965f,nullptr,nullptr},{2.72f,2.84f,&Black,&Black},{2.745f,2.865f,&First,&First}};
    else rows={{.42f,.42f,&First,&Plastic},{.94f,.94f,&First,&First},{1.90f,1.95f,nullptr,nullptr},{2.73f,2.85f,&First,&First}};
    for (int i=0,parts=detail ? 1 : 3;i<=parts;++i) rows.push_back({lerp(b.shoulder(),b.rim(),float(i)/float(parts)),0,&First,&First});
    for (auto& r:rows) if (r.side>=b.shoulder()) r.nose=r.side;
    const float pillar=lerp(b.flat(),b.side(),.45f), fore=6.86f, aft=5.94f;
    halves(g,[&](Geo h,float) {
        std::vector<float> at{pillar,pillar+.06f,b.at(fore-.06f),b.at(aft+.06f)};
        if (!detail) for (float x:{fore,aft}) for (float d:{-.005f,.005f}) at.push_back(b.at(x+d));
        const int round=detail ? detail==2 ? 1 : 2 : 5, waist=detail ? 0 : 3;
        const auto lower=columns(b,at,std::span(&CabAxle,detail==2 ? 0 : 1),round), upper=waist ? columns(b,at,{},round) : lower;
        const auto height=[&](const Column& c,int j) {const Row& r=rows[std::size_t(j)]; return std::max(c.low,c.s<pillar+.01f ? r.nose : r.side);};
        const auto point=[&](float s,float t) {return b.point(s,t);};
        const auto finish=[&](const std::vector<Column>& lines,int i,int j) -> const Mat* {
            const float s=.5f*(lines[i].s+lines[i+1].s), x=b.hub()+b.side()-s;
            const Row& r=rows[std::size_t(j)];
            if (s<pillar) return r.front ? r.front : &pane;
            if (s>b.back()) return &First;
            if (!detail && r.side>.9f && r.side<2.9f && (std::abs(x-fore)<.005f || std::abs(x-aft)<.005f)) return &Gap;
            const bool window=x<fore-.06f && x>aft+.06f;
            if (r.skin==&Black) return window ? &Black : &First;
            return r.skin ? r.skin : window ? &pane : &First;
        };
        if (waist) band(h,b,lower,0,waist,true,height,point,[&](int i,int j) {return finish(lower,i,j);});
        band(h,b,upper,waist,int(rows.size())-1,false,height,point,[&](int i,int j) {return finish(upper,i,j);});
        lid(h,b,upper,First,.01f);
        if (detail<2) well(h,b.half,CabAxle,b.low,detail ? 6 : 12);
    });
    if (coupled) halves(g,[&](Geo h,float) {
        const auto top=[](float x) {return 3.27f+.59f*std::pow(sat((6.96f-x)/1.55f),.62f);};
        skin(h,First,detail ? 3 : 6,detail ? 2 : 5,[&](float u,float v) {
            // From the front edge to the back, and from the middle over a round edge down to the roof.
            const float x=6.96f-1.76f*u*u, high=top(x), round=std::min(.16f,high-3.24f), wide=1.02f+.08f*sat((6.96f-x)/.5f);
            if (v<.4f) return V3{x,(wide-round)*v/.4f,high};
            const V2 d=dir(Quarter*std::min(1.f,(v-.4f)/.4f));
            return V3{x,wide-round+round*d.y,v<.8f ? high-round*(1-d.x) : lerp(high-round,3.22f,(v-.8f)/.2f)};
        },true);
        plate(h,{5.21f,0,3.2f},{5.21f,1.09f,3.2f},{5.21f,1.06f,top(5.2f)-.05f},{5.21f,0,top(5.2f)-.01f},{0,0,3.4f},Hollow);
    });
    if (detail==2) {
        g.box({CabAxle.x,0,.42f},{.84f,2.3f,.84f},Tire);
        axle(g,CabAxle.x,CabAxle.z,b.half-.03f,Hub::Steer,detail);
        if (coupled) {
            g.box({4.4f,0,.55f},{.9f,2.0f,1.0f},Tire);
            axle(g,4.4f,.5f,TrailerHalf-.02f,Hub::Drive,detail);
        }
        plate(g,{b.nose+.02f,-.8f,1.02f},{b.nose+.02f,.8f,1.02f},{b.nose+.02f,.8f,1.74f},{b.nose+.02f,-.8f,1.74f},{99,0,1},Hollow);
        film(mesh,.4f,b.tail);
        return mesh;
    }
    axle(g,CabAxle.x,CabAxle.z,b.half-.03f,Hub::Steer,detail);
    if (coupled) {
        axle(g,4.4f,.5f,TrailerHalf-.02f,Hub::Drive,detail);
        g.box({4.3f,0,1.13f},{.9f,.85f,.07f},Frame); // The plate that carries the trailer.
        for (float s:{1.f,-1.f}) {
            g.box({4.9f,s*.42f,.86f},{3.1f,.10f,.24f},Frame);
            g.box({4.4f,s*.96f,1.06f},{1.12f,.60f,.035f},Plastic);
            roundLamp(g,{3.42f,s*.62f,.86f},{-1,0,0},.075f,StopLens,detail);
            g.tube({5.44f,s*.92f,.70f},{4.96f,s*.92f,.70f},.27f,Alloy,detail ? 7 : 14); // Fuel, or a battery.
        }
        g.tube({5.06f,-.98f,.9f},{5.06f,-.98f,3.3f},.055f,Bright,detail ? 4 : 8);
        if (!detail) {
            for (float y:{-.18f,0.f,.18f}) g.beam({5.14f,y,1.75f},{4.72f,.7f*y,1.35f},.025f,.025f,y==0 ? Mat{0x8c2a20,.6f} : Mat{0x24527a,.6f}); // Air lines.
        }
    }
    for (float s:{1.f,-1.f}) {
        for (int i=0;i<2;++i) {
            const float along=.90f-.20f*float(i);
            V3 p=b.point(along,.70f),n=b.normal(along,.70f);
            p.y*=s; n.y*=s;
            roundLamp(g,p,n,.082f,Mirror,detail);
        }
        // Mirrors on their arms.
        const Shell shell{.nose=7.20f,.tail=7.08f,.half=.13f,.low=1.98f,.high=2.66f,.fore=.05f,.aft=.04f,.roll=.03f};
        if (detail) g.box({7.14f,s*1.43f,2.32f},{.12f,.26f,.68f},Plastic);
        else hood(g.local({0,s*1.43f,0}),shell,Plastic,1);
        plate(g,{shell.tail-.002f,s*1.43f-.10f,2.03f},{shell.tail-.002f,s*1.43f+.10f,2.03f},{shell.tail-.002f,s*1.43f+.10f,2.60f},{shell.tail-.002f,s*1.43f-.10f,2.60f},{-9,s*1.43f,2.3f},Mirror);
        g.beam({7.02f,s*1.16f,2.60f},{7.14f,s*1.43f,2.58f},.03f,.03f,Plastic);
        g.beam({7.02f,s*1.18f,2.05f},{7.14f,s*1.43f,2.05f},.03f,.03f,Plastic);
    }
    const auto front=[&](float across,float z,float out) {const float s=std::abs(across); V3 p=b.point(s,z)+b.normal(s,z)*out; p.y=across; return p;};
    const auto patch=[&](float half,float low,float high,float out,Mat m) {
        for (int i=0;i<4;++i) {
            const float y0=half*(.5f*float(i)-1),y1=half*(.5f*float(i+1)-1);
            plate(g,front(y0,low,out),front(y1,low,out),front(y1,high,out),front(y0,high,out),{99,0,low},m);
        }
    };
    patch(.80f,1.02f,1.74f,.006f,Hollow);
    for (int i=0;i<5;++i) patch(.80f,1.05f+.14f*float(i),1.15f+.14f*float(i),.022f,i==4 ? Bright : Plastic);
    patch(.30f,.60f,.72f,.010f,Mat{0xd9dbd6,.4f});
    // A tinted visor over the windshield, small lamps on the roof, wipers, steps and handles.
    for (int i=0;i<4;++i) {
        const float y0=.94f*(.5f*float(i)-1),y1=.94f*(.5f*float(i+1)-1);
        plate(g,front(y0,2.90f,.02f),front(y1,2.90f,.02f),front(y1,2.80f,.20f),front(y0,2.80f,.20f),{99,0,9},Black);
    }
    for (float y:{-.62f,0.f,.62f}) {
        if (!detail) g.box(front(y,3.06f,.02f),{.05f,.12f,.045f},TurnLens);
        else plate(g,front(y-.06f,3.04f,.04f),front(y+.06f,3.04f,.04f),front(y+.06f,3.09f,.04f),front(y-.06f,3.09f,.04f),{99,0,3},TurnLens);
    }
    if (!detail) for (float y:{-.66f,.12f}) {
        g.beam(front(y,1.93f,.022f),front(y+.28f,2.10f,.022f),.018f,.014f,Black);
        g.beam(front(y-.05f,2.02f,.022f),front(y+.55f,2.18f,.022f),.022f,.012f,Black);
    }
    if (!detail) for (float s:{1.f,-1.f}) {
        g.beam({fore+.05f,s*1.235f,1.15f},{fore+.05f,s*1.235f,1.75f},.03f,.03f,Bright);
        g.box({aft+.12f,s*1.225f,1.70f},{.16f,.03f,.05f},Black);
        g.box({fore-.02f,s*1.10f,.62f},{.34f,.26f,.05f},Alloy);
    }
    // Two seats, a bunk behind a curtain, and the wheel.
    const Mat dash=Dash;
    plate(g,{5.75f,-1.16f,1.20f},{5.75f,1.16f,1.20f},{5.75f,1.12f,3.1f},{5.75f,-1.12f,3.1f},{99,0,2},{0x4c4a46,.95f});
    plate(g,{7.14f,-1.1f,1.86f},{7.14f,1.1f,1.86f},{6.74f,1.1f,1.94f},{6.74f,-1.1f,1.94f},{7,0,99},dash);
    plate(g,{6.74f,-1.1f,1.94f},{6.74f,1.1f,1.94f},{6.74f,1.1f,1.2f},{6.74f,-1.1f,1.2f},{-99,0,2},dash);
    plate(g,{7.1f,-1.15f,1.22f},{7.1f,1.15f,1.22f},{5.75f,1.15f,1.22f},{5.75f,-1.15f,1.22f},{6,0,99},Lining);
    plate(g,{7.0f,-1.1f,3.1f},{7.0f,1.1f,3.1f},{5.75f,1.1f,3.1f},{5.75f,-1.1f,3.1f},{6,0,-99},{0x8a8780,.9f});
    for (float s:{1.f,-1.f}) {
        plate(g,{7.0f,s*1.16f,1.22f},{5.75f,s*1.16f,1.22f},{5.75f,s*1.16f,1.88f},{7.0f,s*1.16f,1.88f},{6,0,1.5f},Lining);
        bench(g,{6.2f,s*.62f,1.22f},.52f,Cloth,Cloth);
    }
    if (!detail) g.torus({6.62f,-.62f,2.02f},unit(V3{-.5f,0,1}),.22f,.016f,dash,14,4);
    film(mesh,.4f,b.tail);
    return mesh;
}

// The vehicles of the apron. Their lamps are always lit.
constexpr Mat Ahead=lit(0xe8f4ff,3.4f), Behind=lit(0xff3524,2.6f), Flash=lit(0xffa62e,4.5f);

void wheels(Geo g,std::span<const Axle> axles,float half,int detail) {
    for (const Axle& w:axles) {
        if (detail>1) g.box({w.x,0,.9f*w.z},{1.7f*w.z,2*half,1.8f*w.z},Tire);
        else axle(g,w.x,w.z,half,Hub::Steer,detail);
    }
}
void beacon(Geo g,V3 p,int detail) {
    if (detail) {g.box(p+Up*.09f,{.14f,.14f,.18f},Flash); return;}
    g.tube(p,p+Up*.05f,.075f,Plastic,10);
    g.ellipsoid(p+Up*.10f,{.06f,.06f,.08f},Flash,10,5);
}
// A ladder of slots in a wall that faces right or left.
void louvres(Geo g,V3 p,V2 size,int slats,Mat m) {
    mark(g,p,size,Hollow);
    for (int i=0;i<slats;++i) g.box(p+V3{0,0,size.y*((float(i)+.5f)/float(slats)-.5f)},{size.x,.02f,.45f*size.y/float(slats)},m);
}

Mesh tanker(int detail) {
    Mesh mesh;
    Geo g{mesh};
    constexpr float mid=2.05f;
    const V2 hull[]{{.001f,2.28f},{.60f,2.22f},{.98f,2.05f},{1.13f,1.84f},{1.17f,1.58f},{1.17f,-4.12f},{1.13f,-4.38f},{.98f,-4.56f},{.60f,-4.67f},{.001f,-4.70f}};
    const Geo tank=g.local({0,0,mid},-Quarter);
    lathe(tank,hull,detail ? 12 : 32,Mat{0xffffff,.24f,.45f,0,Surface::Paint});
    for (float s:{1.f,-1.f}) for (int i=0;i<4;++i) {
        // The stripe lies on the round wall.
        const V2 a=dir(.05f*float(i)-.10f)*1.178f,b=dir(.05f*float(i)-.05f)*1.178f;
        plate(g,{1.5f,s*a.x,mid+a.y},{-4.05f,s*a.x,mid+a.y},{-4.05f,s*b.x,mid+b.y},{1.5f,s*b.x,mid+b.y},{-1,s*9,mid},Second);
    }
    for (float s:{1.f,-1.f}) g.box({-1.12f,s*.42f,.84f},{6.9f,.10f,.24f},Frame);
    for (float x:{1.3f,-1.3f,-4.1f}) g.box({x,0,1.02f},{.18f,1.5f,.30f},Frame);
    g.box({-4.60f,0,.62f},{.12f,2.2f,.17f},Plastic);
    for (float x:{-2.6f,-3.8f}) {
        if (detail>1) g.box({x,0,.45f},{.85f,2.3f,.9f},Tire);
        else axle(g,x,.50f,1.21f,Hub::Drive,detail);
    }
    for (float s:{1.f,-1.f}) {
        roundLamp(g,{-4.665f,s*.94f,.62f},{-1,0,0},.075f,Behind,detail);
        roundLamp(g,{4.545f,s*.47f,.52f},{1,0,0},.06f,Ahead,detail);
        // Pumps and valves in a locker on each side.
        hood(g.local({0,s*.96f,0}),{.nose=.75f,.tail=-1.85f,.half=.24f,.low=.46f,.high=1.12f,.fore=.05f,.aft=.05f,.roll=.04f},First,detail ? 1 : 3);
        g.box({-3.2f,s*.92f,1.06f},{2.4f,.62f,.04f},Plastic);
        if (detail) continue;
        g.box({-2.0f,s*.92f,.80f},{.04f,.62f,.55f},Plastic); // The mud flaps.
        for (int i=0;i<7;++i) mark(g,{-.55f,s*1.203f,.54f+.065f*float(i)},{2.4f,.010f},Gap);
        mark(g,{-.55f,s*1.203f,1.02f},{2.45f,.045f},lit(0xffa62e,2.2f));
        roundLamp(g,{-4.665f,s*.74f,.62f},{-1,0,0},.055f,TurnLens,0);
        g.beam({1.2f,s*.32f,3.46f},{-3.9f,s*.32f,3.46f},.03f,.03f,Bright);
        for (int i=0;i<4;++i) g.beam({1.2f-1.7f*float(i),s*.32f,3.18f},{1.2f-1.7f*float(i),s*.32f,3.46f},.03f,.03f,Bright);
    }
    if (!detail) {
        for (float x:{1.0f,-.9f,-2.8f}) {
            const V2 hoop[]{{1.166f,x+.04f},{1.186f,x},{1.166f,x-.04f}};
            lathe(tank,hoop,32,Alloy);
        }
        for (float x:{.2f,-1.8f,-3.4f}) g.tube({x,0,3.2f},{x,0,3.36f},.22f,Alloy,12);
    }
    g.box({-1.35f,0,3.225f},{5.2f,.5f,.04f},Frame);
    film(mesh,.4f,-4.7f);
    return mesh;
}

Mesh tugBody(int detail) {
    Mesh mesh;
    Geo g{mesh};
    const int round=detail ? 1 : 4;
    constexpr Axle axles[]{{.95f,.31f,.38f},{-1.f,.31f,.38f}};
    hood(g,{.nose=1.50f,.tail=-1.50f,.half=.82f,.low=.24f,.high=.84f,.fore=.24f,.aft=.14f,.roll=.06f},First,round,axles);
    hood(g,{.nose=1.40f,.tail=.30f,.half=.68f,.low=.82f,.high=1.03f,.fore=.24f,.aft=.05f,.roll=.08f},First,round);
    hood(g,{.nose=1.545f,.tail=1.34f,.half=.84f,.low=.27f,.high=.45f,.fore=.17f,.aft=.02f,.roll=.03f},Plastic,round);
    hood(g,{.nose=.48f,.tail=-1.30f,.half=.74f,.low=1.60f,.high=1.68f,.fore=.16f,.aft=.16f,.roll=.05f},First,round);
    wheels(g,axles,.82f,detail);
    for (float s:{1.f,-1.f}) {
        g.beam({.44f,s*.60f,1.0f},{.36f,s*.66f,1.62f},.045f,.045f,Frame);
        g.beam({-1.20f,s*.66f,.82f},{-1.20f,s*.66f,1.62f},.045f,.045f,Frame);
        roundLamp(g,{1.505f,s*.46f,.65f},{1,0,0},.085f,Ahead,detail);
        roundLamp(g,{-1.505f,s*.58f,.62f},{-1,0,0},.06f,Behind,detail);
        mark(g,{-.02f,s*.824f,.35f},{1.05f,.12f},Second);
    }
    beacon(g,{-.4f,0,1.68f},detail);
    if (detail) {
        g.box({-.80f,0,1.1f},{.12f,1.2f,.6f},Cloth);
    } else {
        for (float s:{1.f,-1.f}) mark(g,{-.02f,s*.823f,.60f},{1.05f,.010f},Gap);
        bench(g,{-.60f,0,.44f},1.2f,Cloth,Cloth);
        g.box({.34f,0,1.10f},{.12f,1.1f,.20f},Dash);
        g.beam({.30f,-.30f,1.10f},{.12f,-.30f,1.17f},.03f,.03f,Dash);
        g.torus({.10f,-.30f,1.18f},unit(V3{-.6f,0,1}),.17f,.014f,Dash,14,4);
        g.box({-1.52f,0,.36f},{.06f,.26f,.16f},Frame);
    }
    film(mesh,.24f,-1.5f);
    return mesh;
}

Mesh stairs(int detail) {
    Mesh mesh;
    Geo g{mesh};
    const int round=detail ? 1 : 4;
    constexpr Axle axles[]{{2.7f,.42f,.50f},{-2.5f,.42f,.50f}};
    hood(g,{.nose=4.00f,.tail=-3.98f,.half=1.06f,.low=.40f,.high=1.00f,.fore=.24f,.aft=.14f,.roll=.06f},First,round,axles);
    hood(g,{.nose=4.06f,.tail=3.74f,.half=1.08f,.low=.36f,.high=.58f,.fore=.26f,.aft=.02f,.roll=.03f},Plastic,round);
    g.box({-.75f,0,1.005f},{6.1f,1.86f,.02f},Plastic);
    wheels(g,axles,1.06f,detail);
    // A cab for one, right of the foot of the flight.
    Geo booth=g.local({0,.54f,0});
    const Mat glass=detail>1 ? Smoke : clear(100);
    hood(booth,{.nose=3.88f,.tail=2.62f,.half=.52f,.low=.98f,.high=1.56f,.fore=.14f,.aft=.08f,.roll=.03f},First,round);
    hood(booth,{.nose=3.72f,.tail=2.58f,.half=.53f,.low=2.24f,.high=2.37f,.fore=.14f,.aft=.08f,.roll=.05f},First,round);
    const auto corner=[](float x,float s,float up) {return V3{x>3 ? 3.80f-.16f*up : 2.66f-.01f*up,s*(.49f-.02f*up),1.55f+.70f*up};};
    const V3 middle{3.2f,0,1.9f};
    plate(booth,corner(9,-1,0),corner(9,1,0),corner(9,1,1),corner(9,-1,1),{99,0,1.9f},glass);
    plate(booth,corner(0,-1,0),corner(0,1,0),corner(0,1,1),corner(0,-1,1),{-99,0,1.9f},glass);
    for (float s:{1.f,-1.f}) {
        plate(booth,corner(9,s,0),corner(0,s,0),corner(0,s,1),corner(9,s,1),middle+V3{0,s*99,0},glass);
        for (float x:{9.f,0.f}) booth.beam(corner(x,s,0),corner(x,s,1),.055f,.055f,Black);
    }
    if (!detail) {
        bench(booth,{3.02f,0,.98f},.50f,Cloth,Cloth);
        booth.box({3.64f,0,1.60f},{.22f,.86f,.06f},Dash);
        booth.torus({3.44f,0,1.72f},unit(V3{-.6f,0,1}),.17f,.014f,Dash,14,4);
        for (float s:{1.f,-1.f}) mark(booth,{2.98f,s*.523f,1.26f},{.010f,.50f},Gap);
    }
    beacon(booth,{3.1f,0,2.37f},detail);
    // The flight rises towards the back, over the axle.
    const V3 foot{2.52f,-.1f,1.02f},head{-3.05f,-.1f,4.06f};
    const int steps=detail ? 7 : 16;
    for (int i=1;i<steps;++i) g.box(lerp(foot,head,float(i)/float(steps)),{detail ? .7f : .30f,1.50f,.05f},Alloy);
    g.box({-3.50f,-.1f,4.06f},{.98f,1.62f,.08f},Alloy);
    for (float s:{1.f,-1.f}) {
        const V3 side{0,s*.79f,0},rail=side+Up*1.02f;
        g.beam(foot+side,head+side,.05f,.30f,Second);
        g.beam(head+side,V3{-3.98f,-.1f,4.06f}+side,.05f,.20f,Second);
        g.tube(foot+rail,head+rail,.028f,Bright,6);
        g.tube(head+rail,V3{-3.96f,-.1f,4.06f}+rail,.028f,Bright,6);
        g.tube({-3.30f,-.1f+s*.62f,.95f},{-3.30f,-.1f+s*.62f,4.0f},.075f,Frame,detail ? 5 : 10);
        roundLamp(g,{4.005f,s*.72f,.76f},{1,0,0},.09f,Ahead,detail);
        roundLamp(g,{-3.985f,s*.82f,.72f},{-1,0,0},.07f,Behind,detail);
        if (detail) continue;
        g.tube(foot+side+Up*.55f,head+side+Up*.55f,.016f,Bright,5);
        for (int i=0;i<=6;++i) {const V3 p=lerp(foot,head,float(i)/6)+side; g.tube(p,p+Up*1.02f,.018f,Bright,5);}
        g.tube({-3.96f,-.1f+s*.79f,4.06f},{-3.96f,-.1f+s*.79f,5.08f},.018f,Bright,5);
        g.tube({-3.30f,-.1f+s*.62f,.95f},{-3.30f,-.1f+s*.62f,2.4f},.10f,Alloy,10);
        g.beam({-1.1f,-.1f+s*.62f,1.0f},{-3.2f,-.1f+s*.62f,3.9f},.07f,.07f,Frame);
        for (float x:{-3.75f,2.05f}) mark(g,{x,s*1.064f,.62f},{.16f,.07f},TurnLens);
    }
    if (!detail) for (float z:{1.7f,3.2f}) g.beam({-3.30f,-.72f,z},{-3.30f,.52f,z+.6f},.05f,.05f,Frame);
    film(mesh,.4f,-4.f);
    return mesh;
}

Mesh belt(int detail) {
    Mesh mesh;
    Geo g{mesh};
    const int round=detail ? 1 : 4;
    constexpr Axle axles[]{{1.5f,.36f,.44f},{-2.2f,.36f,.44f}};
    hood(g,{.nose=2.28f,.tail=-3.08f,.half=1.00f,.low=.32f,.high=.88f,.fore=.22f,.aft=.12f,.roll=.06f},First,round,axles);
    hood(g,{.nose=2.34f,.tail=2.03f,.half=1.02f,.low=.28f,.high=.48f,.fore=.24f,.aft=.02f,.roll=.03f},Plastic,round);
    wheels(g,axles,1.00f,detail);
    // The engine, the seat and the wheel, all left of the belt.
    Geo left=g.local({0,-.56f,0});
    hood(left,{.nose=-1.05f,.tail=-2.85f,.half=.36f,.low=.86f,.high=1.20f,.fore=.08f,.aft=.08f,.roll=.05f},First,round);
    hood(left,{.nose=.80f,.tail=.42f,.half=.34f,.low=.86f,.high=1.24f,.fore=.10f,.aft=.05f,.roll=.05f},First,round);
    const V3 low{-3.68f,.35f,1.0f},high{3.68f,.35f,2.5f};
    g.beam(low,high,.80f,.12f,Hollow);
    g.beam(low+Up*.11f,high+Up*.11f,.78f,.04f,Tire);
    for (float s:{1.f,-1.f}) {
        const V3 side{0,s*.44f,0};
        g.beam(low+side,high+side,.06f,.26f,Second);
        g.tube(lerp(low,high,.655f)+V3{-.75f,s*.26f,-1.15f},lerp(low,high,.80f)+V3{0,s*.26f,-.1f},.045f,Bright,detail ? 5 : 8);
        g.box({-2.75f,.35f+s*.30f,.98f},{.24f,.10f,.36f},Frame);
        roundLamp(g,{2.285f,s*.70f,.66f},{1,0,0},.08f,Ahead,detail);
        roundLamp(g,{-3.085f,s*.78f,.64f},{-1,0,0},.06f,Behind,detail);
        if (detail) continue;
        const V3 end=s>0 ? high : low;
        g.tube(end+V3{0,-.42f,.02f},end+V3{0,.42f,.02f},.105f,Alloy,12);
        g.tube(lerp(low,high,.655f)+V3{-.75f,s*.26f,-1.15f},lerp(low,high,.72f)+V3{-.35f,s*.26f,-.62f},.075f,Frame,10);
        mark(g,{-.35f,s*1.004f,.52f},{2.6f,.010f},Gap);
        louvres(left,{-1.95f,s*.365f,1.02f},{1.2f,.18f},4,First);
    }
    if (!detail) {
        bench(left,{-.42f,0,.48f},.50f,Cloth,Cloth);
        left.torus({.34f,0,1.34f},unit(V3{-.6f,0,1}),.17f,.014f,Dash,14,4);
        left.beam({.52f,0,1.18f},{.35f,0,1.33f},.03f,.03f,Dash);
        for (int i=1;i<18;++i) g.box(lerp(low,high,float(i)/18)+Up*.135f,{.03f,.76f,.02f},Tire); // The cleats of the belt.
    }
    film(mesh,.32f,-3.1f);
    return mesh;
}

Mesh generator(int detail) {
    Mesh mesh;
    Geo g{mesh};
    constexpr Axle axles[]{{.88f,.30f,.37f},{-.88f,.30f,.37f}};
    hood(g,{.nose=1.40f,.tail=-1.40f,.half=.80f,.low=.38f,.high=1.80f,.fore=.12f,.aft=.12f,.roll=.08f},First,detail ? 1 : 4,axles);
    wheels(g,axles,.80f,detail);
    for (float s:{1.f,-1.f}) {
        const Mat lamp=lit(0x6affb2,1.5f);
        if (detail) {
            mark(g,{-.40f,s*.804f,1.24f},{1.4f,.70f},Hollow);
            mark(g,{.86f,s*.804f,1.44f},{.30f,.14f},lamp);
            continue;
        }
        louvres(g,{-.40f,s*.803f,1.24f},{1.4f,.70f},9,First);
        mark(g,{.86f,s*.803f,1.42f},{.56f,.34f},Black);
        mark(g,{.80f,s*.806f,1.46f},{.30f,.14f},lamp);
        for (int i=0;i<3;++i) mark(g,{.70f+.12f*float(i),s*.806f,1.32f},{.05f,.05f},i ? TurnLens : StopLens);
        for (float x:{.40f,-1.20f}) mark(g,{x,s*.803f,1.18f},{.010f,1.10f},Gap);
        mark(g,{-.40f,s*.803f,.74f},{1.6f,.010f},Gap);
        g.beam({1.43f,s*.22f,.44f},{1.46f,s*.05f,1.15f},.05f,.05f,Frame); // The tow bar, folded up.
    }
    for (float s:{1.f,-1.f}) {
        const float x=s*1.404f;
        plate(g,{x,-.50f,.90f},{x,.50f,.90f},{x,.50f,1.56f},{x,-.50f,1.56f},{s*99,0,1},Hollow);
        if (!detail) for (int i=0;i<8;++i) g.box({x,0,.94f+.082f*float(i)},{.02f,1.0f,.036f},First);
    }
    if (!detail) g.tube({-.95f,.42f,1.78f},{-.95f,.42f,1.96f},.045f,Frame,8);
    film(mesh,.38f,-1.4f);
    return mesh;
}

template<std::size_t N,class Make>
const Mesh& once(std::size_t i,Make make) {
    static std::array<Mesh,N> meshes;
    static std::array<std::once_flag,N> made;
    std::call_once(made[i],[&] {meshes[i]=make();});
    return meshes[i];
}
// The same words on both sides.
void sides(Geo g,V3 p,std::string_view line,float height,Mat m,int detail) {
    if (detail<2) for (float s:{1.f,-1.f}) words(g,{p.x,s*p.y,p.z},{0,s,0},line,height,m);
}
// Draws a vehicle twice, in full and plain, when its tile shows the full one only close by. Further away its outline is enough.
template<class Draw>
bool both(Geo g,int detail,Draw draw) {
    if (detail>1 || !g.mesh.closeups) return false;
    if (detail) {
        draw(g,2);
        return true;
    }
    auto& groups=*g.mesh.closeups;
    const auto far=[&](const Closeup& c) {return len2(c.at-g.frame.origin);};
    auto group=std::min_element(groups.begin(),groups.end(),[&](const Closeup& a,const Closeup& b) {return far(a)<far(b);});
    if (group==groups.end() || (far(*group)>12*12 && groups.size()<Closeup::Most)) group=groups.insert(groups.end(),{g.frame.origin,{},{}});
    draw(Geo{group->full,g.frame},0);
    draw(Geo{group->plain,g.frame},1);
    return true;
}
} // namespace

void nightBus(Geo g,unsigned seed,int detail) {
    if (both(g,detail,[&](Geo at,int level) {nightBus(at,seed,level);})) return;
    // Most run in the colors of the city, some are older or on loan.
    struct Coat {RGB first,second;};
    constexpr Coat coats[]{{0x24463f,0xcfcabb},{0x24463f,0xcfcabb},{0x24463f,0xcfcabb},{0x6a2c27,0xc9c0ac},{0x39505f,0xc6c9c6},{0x24463f,0xcfcabb},{0xa57e35,0xb9b3a4},{0x6a2c27,0xc9c0ac}};
    const Coat& coat=coats[seed>>2&7];
    const bool tall=seed&2,lights=seed&32;
    const float wear=.45f+.55f*float(seed>>18&255)/255;
    stamp(g,once<12>(std::size_t(detail*4+tall*2+lights),[&] {return coach(tall,lights,detail);}),coat.first,coat.second,wear);
    if (detail>1) return;
    constexpr std::string_view ends[]{"SKYPORT","HELIX","KILN","QUAY"};
    const char line[]{char('1'+seed%9),char('0'+(seed>>8)%10)};
    const std::string_view number{line,2};
    const float z=tall ? 2.39f : 2.50f, x=tall ? -.052f : -.086f;
    const Mat amber=lit(0xffa83a,lights ? 2.6f : .7f);
    words(g,{x,-.52f,z},{1,0,0},number,.20f,amber);
    words(g,{x,.24f,z},{1,0,0},ends[seed>>12&3],.17f,amber);
    words(g,{.004f,0,.80f},{1,0,0},number,.10f,lettering(coat.first));
    for (float s:{1.f,-1.f}) {
        words(g,{tall ? -4.1f : -5.62f,s*(BusHalf+.006f),tall ? 2.44f : .88f},{0,s,0},"CITY BUS",tall ? .26f : .15f,lettering(tall ? coat.second : coat.first));
        words(g,{-2.95f,s*(BusHalf+.006f),.89f},{0,s,0},number,.13f,lettering(coat.first));
    }
    words(g,{-BusLength-.012f,0,1.16f},{-1,0,0},"CITY BUS",.10f,lettering(coat.first));
}

void semiTrailer(Geo g,Load load,RGB color,std::string_view name,unsigned seed,int detail) {
    if (both(g,detail,[&](Geo at,int level) {semiTrailer(at,load,color,name,seed,level);})) return;
    const float wear=.5f+.5f*float(seed>>10&255)/255;
    stamp(g,once<15>(std::size_t(int(load)*3+detail),[&] {return semi(load,detail);}),color,0xcfd1cd,wear);
    if (load==Load::Flat) return;
    const bool tank=load==Load::Tank;
    for (float s:{1.f,-1.f}) words(g,{-2.2f,s*(tank ? 1.19f : TrailerHalf+.016f),tank ? 2.36f : 2.75f},{0,s,0},name,tank ? .62f : 1.05f,lettering(color));
}

void truckCab(Geo g,RGB color,unsigned seed,bool coupled,int detail) {
    if (both(g,detail,[&](Geo at,int level) {truckCab(at,color,seed,coupled,level);})) return;
    stamp(g,once<6>(std::size_t(detail+(coupled ? 3 : 0)),[&] {return cab(coupled,detail);}),color,color,.35f+.6f*float(seed>>14&255)/255);
}

void fuelTruck(Geo g,int detail) {
    if (g.fixture({9.4f,2.55f},3.4f) || g.mesh.fixturesOnly()) return;
    if (both(g,detail,fuelTruck)) return;
    constexpr RGB color=0x1f8f86;
    stamp(g,once<3>(std::size_t(detail),[&] {return tanker(detail);}),0xdfe4e4,color,.6f);
    sides(g,{-1.3f,1.196f,2.05f},"SKYFUEL",.36f,lettering(color),detail);
    truckCab(g.local({-2.8f,0,0}),color,0,false,detail);
    beacon(g.local({3.3f,0,3.29f}),{},detail);
}
void tug(Geo g,int detail) {
    if (g.fixture({3.1f,1.7f},1.7f) || g.mesh.fixturesOnly()) return;
    if (both(g,detail,tug)) return;
    stamp(g,once<3>(std::size_t(detail),[&] {return tugBody(detail);}),0xe8e4d6,0xe3a92f,.6f);
}
void stairTruck(Geo g,int detail) {
    if (g.fixture({8.2f,2.3f},3.2f) || g.mesh.fixturesOnly()) return;
    if (both(g,detail,stairTruck)) return;
    stamp(g,once<3>(std::size_t(detail),[&] {return stairs(detail);}),0xe6e8e4,0xe3a92f,.6f);
    sides(g,{.1f,1.065f,.62f},"SKYPORT",.24f,lettering(0xe6e8e4),detail);
}
void beltLoader(Geo g,int detail) {
    if (g.fixture({7.6f,2.1f},1.5f) || g.mesh.fixturesOnly()) return;
    if (both(g,detail,beltLoader)) return;
    stamp(g,once<3>(std::size_t(detail),[&] {return belt(detail);}),0xe0a030,0xd8dcd8,.7f);
    sides(g,{-.35f,1.005f,.67f},"SKYPORT",.18f,lettering(0xe6e8e4),detail);
}
void generatorCart(Geo g,int detail) {
    if (g.fixture({3,1.7f},1.9f) || g.mesh.fixturesOnly()) return;
    if (both(g,detail,generatorCart)) return;
    stamp(g,once<3>(std::size_t(detail),[&] {return generator(detail);}),0xd8dcd8,0xd8dcd8,.6f);
    sides(g,{.86f,.804f,1.02f},"400 HZ",.13f,lettering(0xd8dcd8),detail);
}

} // namespace night

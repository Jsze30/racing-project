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

// What the weather leaves of the paint on wagons and containers. It mirrors nothing, and its names do not shine at night.
void dull(Geo g,std::size_t start) {
    for (auto& v:std::span(g.mesh.vertices).subspan(start)) if (v.mat.surface==Surface::Paint) {
        v.mat.surface=Surface::Plain;
        v.mat.rough=std::max(v.mat.rough,.52f);
    }
}
Mat faded(RGB skin) {
    Mat ink=lettering(skin);
    ink.glow*=.15f;
    return ink;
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

// A rib on a wall that looks along +Y or -Y, with three visible sides.
void rib(Geo g,V3 p,V2 size,float deep,Mat m) {
    const float x=.5f*size.x,z=.5f*size.y,s=p.y>0 ? 1.f : -1.f,out=p.y+s*deep;
    plate(g,{p.x-x,out,p.z-z},{p.x+x,out,p.z-z},{p.x+x,out,p.z+z},{p.x-x,out,p.z+z},{p.x,99*s,p.z},m);
    if (size.x<size.y) for (float e:{-1.f,1.f}) plate(g,{p.x+e*x,p.y,p.z-z},{p.x+e*x,out,p.z-z},{p.x+e*x,out,p.z+z},{p.x+e*x,p.y,p.z+z},{p.x+e*99,p.y,p.z},m);
    else for (float e:{-1.f,1.f}) plate(g,{p.x-x,p.y,p.z+e*z},{p.x-x,out,p.z+e*z},{p.x+x,out,p.z+e*z},{p.x+x,p.y,p.z+e*z},{p.x,p.y,p.z+e*99},m);
}
// One face of a steel container, uncolored: its long side, its doors, its front end or its roof. The wall stands at the origin and looks along +Y.
enum class Face {Side,Doors,Front,Roof};
constexpr float BoxHalf=1.22f, BoxHigh=2.59f;
void boxFace(Geo g,Face face,float length,float high,int detail) {
    const float half=face==Face::Side ? .5f*length : BoxHalf, post=face==Face::Side ? .17f : .11f, low=.15f, top=high-.12f;
    const auto panel=[&](float x0,float x1,float z0,float z1,float y,Mat m) {plate(g,{x0,y,z0},{x1,y,z0},{x1,y,z1},{x0,y,z1},{0,99,1},m);};
    if (face==Face::Roof) {
        // Here the wall lies on its back: X along the box, Y across it.
        const float end=.5f*length;
        const auto lay=[&](float x0,float x1,float y,float z,Mat m) {plate(g,{x0,-y,z},{x1,-y,z},{x1,y,z},{x0,y,z},{0,0,99},m);};
        lay(-end,end,BoxHalf,high,First);
        if (!detail) for (float x=-end+.42f;x<end-.3f;x+=.56f) lay(x,x+.15f,BoxHalf-.14f,high+.012f,Fold);
        return;
    }
    // The frame, and between it folds of sheet steel or two doors.
    panel(-half,half,0,low,0,First);
    panel(-half,half,top,high,0,First);
    if (detail<2) for (float s:{-1.f,1.f}) panel(s>0 ? half-post : -half,s>0 ? half : post-half,low,top,0,First);
    const float in=half-post;
    if (!detail) {
        plate(g,{-in,0,low},{in,0,low},{in,-.05f,low},{-in,-.05f,low},{0,0,99},First);
        plate(g,{-in,0,top},{in,0,top},{in,-.05f,top},{-in,-.05f,top},{0,0,-99},Fold);
        for (float s:{-1.f,1.f}) {
            plate(g,{s*in,0,low},{s*in,-.05f,low},{s*in,-.05f,top},{s*in,0,top},{0,0,1},First);
            // The castings at the corners, where the crane takes hold.
            for (float z:{.06f,high-.06f}) {
                panel(s*(half-.089f)-.089f,s*(half-.089f)+.089f,z-.06f,z+.06f,.006f,Fold);
                panel(s*(half-.089f)-.045f,s*(half-.089f)+.045f,z-.028f,z+.028f,.008f,Hollow);
            }
        }
    }
    if (face!=Face::Doors) {
        const int n=int((2*in)/.278f+.5f);
        const float pitch=2*in/float(n);
        std::vector<V3> lines; // Way along the wall, depth, and how far the light turns there.
        if (detail>1) lines={{-half,0,0},{half,0,0}};
        else for (int i=0;i<=n;++i) {
            const float x=-in+pitch*float(i);
            if (i==n) lines.push_back({x,-.004f,0});
            // From afar only the slopes of the folds count, for the light on them.
            else if (detail) lines.insert(lines.end(),{{x+.42f*pitch,-.004f,.45f},{x+.92f*pitch,-.004f,-.45f}});
            else lines.insert(lines.end(),{{x,-.004f,-.34f},{x+.34f*pitch,-.004f,.34f},{x+.5f*pitch,-.040f,.34f},{x+.84f*pitch,-.040f,-.34f}});
        }
        if (detail==1) lines.insert(lines.begin(),{-in,-.004f,0});
        const auto first=std::uint32_t(g.mesh.vertices.size());
        for (const V3& l:lines) for (float z:{low,top}) g.vertex({l.x,l.y,z},{l.z,1,0},{},First);
        for (std::uint32_t i=0;i+1<lines.size();++i) {
            const auto a=first+2*i;
            g.face(a,a+3,a+2);
            g.face(a,a+1,a+3);
        }
        return;
    }
    panel(-in,in,low,top,-.045f,Hollow);
    for (float s:{-1.f,1.f}) {
        // A leaf with three shallow beads, on its hinges, shut by two bars that turn into keepers above and below.
        panel(s>0 ? .012f : -in+.012f,s>0 ? in-.012f : -.012f,low+.012f,top-.012f,-.030f,First);
        const float mid=.5f*in;
        if (detail>1) continue;
        for (float x:{mid-.24f,mid+.26f}) {
            if (detail) {
                panel(s*x-.022f,s*x+.022f,.03f,high-.03f,.012f,Alloy);
                continue;
            }
            g.tube({s*x,.018f,.04f},{s*x,.018f,high-.04f},.020f,Alloy,6,false);
            for (float z:{.085f,high-.085f}) g.box({s*x,.018f,z},{.12f,.05f,.075f},Alloy);
            for (float z:{.62f,1.46f,2.02f}) panel(s*x-.05f,s*x+.05f,z-.035f,z+.035f,.042f,Fold);
            g.beam({s*x,.045f,1.02f},{s*(x-.34f),.050f,.99f},.022f,.040f,Alloy);
        }
        if (detail) continue;
        for (float z:{.72f,1.30f,1.88f}) rib(g.local({0,-1,0}),{s*mid,.970f,z},{in-.14f,.09f},.018f,First);
        for (float z:{.34f,.98f,1.62f,2.26f}) panel(s*(in+.01f)-.07f,s*(in+.01f)+.07f,z-.05f,z+.05f,.004f,Fold);
    }
}
// Where a face of a box of this length stands, in the order of the bits in OPEN.
constexpr Face Faces[]{Face::Side,Face::Side,Face::Doors,Face::Front,Face::Roof};
Geo boxWall(Geo g,int i,float length) {
    const float end=.5f*length;
    return i==0 ? g.local({0,BoxHalf,0}) : i==1 ? g.local({0,-BoxHalf,0},Pi) : i==2 ? g.local({end,0,0},-Quarter) : i==3 ? g.local({-end,0,0},Quarter) : g;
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
    } else if (load==Load::Flat) {
        for (int i=0;i<5;++i) boxFace(boxWall(g.local({-3.6f,0,1.27f},Pi),i,9.76f),Faces[i],9.76f,2.47f,detail);
        g.box({-2.2f,0,1.21f},{13.4f,2.46f,.12f},Mat{0x5f5142,.85f});
        g.box({4.46f,0,1.8f},{.08f,2.3f,1.2f},Alloy); // The headboard.
    } else {
        const bool curtain=load==Load::Curtain;
        const Shell b{.nose=Trailer.y,.tail=Trailer.x,.half=TrailerHalf,.low=TrailerLow,.high=TrailerHigh,.fore=load==Load::Cold ? .10f : .05f,.aft=.03f,.roll=.025f};
        const float foot=.12f, eave=b.shoulder()-.09f;
        // Seams of the panels, or folds of a curtain that hangs between its rails.
        const float pitch=curtain ? .68f : 1.36f;
        std::vector<float> at;
        if (detail<2) for (int i=0;float(i)*pitch<b.nose-b.tail-.3f;++i) {
            const float x=b.nose-.16f-pitch*float(i);
            if (curtain) {
                // From afar only the slopes of the folds count, for the light on them.
                if (detail) at.push_back(b.at(x-.5f*pitch));
                else for (float t:{.25f,.75f}) at.push_back(b.at(x-t*pitch));
                for (float d:{-.024f,.024f}) at.push_back(b.at(x+d));
            } else if (!detail) for (float d:{-.006f,.006f}) at.push_back(b.at(x+d));
        }
        const std::vector<float> heights{b.low,b.low+foot,eave,b.shoulder(),b.rim()};
        halves(g,[&](Geo h,float) {
            const auto lines=columns(b,at,{},detail ? 1 : 2), plain=columns(b,{},{},detail ? 1 : 2);
            const Mat skin=curtain ? Cover : First, strap{0x4b4e50,.8f};
            const auto height=[&](const Column&,int j) {return heights[std::size_t(j)];};
            const auto point=[&](float s,float t) {
                V3 p=b.point(s,t);
                if (detail<2 && curtain && s>b.side() && s<b.back()) {
                    const float x=b.hub()+b.side()-s, between=detail ? 1 : smooth(b.low+foot,b.low+.5f,t)*(1-smooth(eave-.3f,eave,t));
                    if (x<b.nose-.16f && x>b.tail+.16f) p.y+=.012f*std::sin(Tau*(b.nose-.16f-x)/pitch)*between;
                }
                return p;
            };
            const auto finish=[&](const std::vector<Column>& on,int i,int j) {
                const float s=.5f*(on[i].s+on[i+1].s), x=b.hub()+b.side()-s;
                if (j!=1) return &Alloy;
                if (s>b.back()+.02f || s<b.side()) return &First;
                if (detail>(curtain ? 1 : 0)) return &skin;
                const float t=(b.nose-.16f-x)/pitch, off=std::abs(t-std::round(t))*pitch;
                if (curtain) return off<.024f ? &strap : &skin;
                return off<.006f ? &Gap : &skin;
            };
            // Only the wall between the rails has folds or seams.
            band(h,b,plain,0,1,true,height,point,[&](int i,int j) {return finish(plain,i,j);});
            band(h,b,lines,1,2,true,height,point,[&](int i,int j) {return finish(lines,i,j);});
            band(h,b,plain,2,int(heights.size())-1,false,height,point,[&](int i,int j) {return finish(plain,i,j);});
            lid(h,b,plain,Second,.012f);
        });
        plate(g,{b.nose,-b.half,b.low},{b.nose,b.half,b.low},{b.tail,b.half,b.low},{b.tail,-b.half,b.low},{0,0,-99},Hollow);
        if (detail<2) {
            doors(g,b.tail,b.half,b.low,b.high,First,detail);
            for (float s:{1.f,-1.f}) for (int i=0;i<10;++i) mark(g,{3.9f-1.36f*float(i),s*(TrailerHalf+.006f),TrailerLow+.06f},{.30f,.045f},i%2 ? Mat{0xd9d5c6,.25f} : Mat{0x8f2018,.28f});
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

constexpr Axle CamperAxles[]{{2.72f,.37f,.46f},{-1.95f,.37f,.46f}};
constexpr float CamperHalf=1.15f;

// A motorhome from its middle: a van in front, a living room behind it and a bed over the cab. The door is on the right.
Mesh camper(bool lights,int detail) {
    Mesh mesh;
    Geo g{mesh};
    const int round=detail ? 1 : 3;
    const Mat pane=lights ? lit(0xffd79c,.9f) : Mat{0x4a5a62,.12f,.10f,.06f,Surface::Glass};
    // Walls with a finish for every row, on the wheels of their own axle.
    const auto walls=[&](const Shell& b,std::span<const Row> rows,const Axle& w,auto finish) {
        halves(g,[&](Geo h,float side) {
            const std::span axles{&w,1};
            const auto at=columns(b,detail ? std::vector<float>{} : std::vector{b.side()+.05f,b.at(2.40f),b.at(1.62f)},axles,round);
            band(h,b,at,0,int(rows.size())-1,false,[&](const Column& c,int j) {return std::max(c.low,rows[std::size_t(j)].side);},
                 [&](float s,float t) {return b.point(s,t);},[&](int i,int j) {return finish(.5f*(at[std::size_t(i)].s+at[std::size_t(i)+1].s),rows[std::size_t(j)],side);});
            lid(h,b,at,First,.01f);
            well(h,b.half,w,b.low,detail ? 6 : 12);
        });
    };
    const Shell home{.nose=1.5f,.tail=-3.52f,.half=CamperHalf,.low=.42f,.high=2.95f,.fore=.05f,.aft=.16f,.roll=.13f};
    const Row room[]{{.42f,0,&Plastic,{}},{.60f,0,&First,{}},{1.02f,0,&Second,{}},{1.25f,0,&First,{}},{home.shoulder(),0,&First,{}},{home.rim(),0,&First,{}}};
    walls(home,room,CamperAxles[1],[](float,const Row& r,float) {return r.skin;});
    const Shell van{.nose=3.60f,.tail=1.45f,.half=1.07f,.low=.42f,.high=2.20f,.fore=.34f,.aft=.03f,.roll=.10f,.turn=.16f,.lean={.92f,0},.from=1.10f};
    const Row nose[]{{.42f,0,&Plastic,{}},{.68f,0,&First,{}},{1.10f,0,&Black,{}},{1.14f,0,nullptr,{}},{van.shoulder(),0,&First,{}},{van.rim(),0,&First,{}}};
    walls(van,nose,CamperAxles[0],[&](float s,const Row& r,float) {
        if (r.skin) return r.skin==&Black && s>van.side() ? &First : r.skin;
        const bool glazed=s<van.side() || (s>van.at(2.40f) && s<van.at(1.62f));
        return glazed ? &Smoke : &First;
    });
    hood(g,{.nose=3.18f,.tail=1.4f,.half=CamperHalf,.low=2.08f,.high=2.95f,.fore=.40f,.aft=.03f,.roll=.13f,.turn=.16f,.lean={.22f,0},.from=2.1f},First,round);
    plate(g,{3.05f,-.95f,2.085f},{3.05f,.95f,2.085f},{1.5f,1.13f,2.085f},{1.5f,-1.13f,2.085f},{2,0,-9},Plastic);
    plate(g,{3.3f,-.95f,.44f},{3.3f,.95f,.44f},{-3.4f,.95f,.44f},{-3.4f,-.95f,.44f},{0,0,-9},Hollow);
    for (const Axle& w:CamperAxles) axle(g,w.x,w.z,w.x>0 ? 1.04f : 1.11f,Hub::Steer,detail);
    // Windows in black frames, with curtains behind the glass.
    const auto window=[&](float s,float x,float z,V2 size) {
        const float y=s*(CamperHalf+.012f),out=s*.008f;
        const auto panel=[&](float from,float to,float in,Mat m) {
            plate(g,{x+from,y+out*in,z-.5f*size.y+.04f*in},{x+to,y+out*in,z-.5f*size.y+.04f*in},{x+to,y+out*in,z+.5f*size.y-.04f*in},{x+from,y+out*in,z+.5f*size.y-.04f*in},{x,s*99,z},m);
        };
        const float half=.5f*size.x;
        panel(-half,half,0,Black);
        panel(.04f-half,half-.04f,1,pane);
        if (!detail) for (float e:{-1.f,1.f}) panel(e<0 ? .05f-half : half-.17f,e<0 ? .17f-half : half-.05f,1.5f,{0xc7b89c,.9f,0,lights ? .35f : .05f});
    };
    for (float s:{1.f,-1.f}) {
        window(s,-2.55f,1.92f,{1.15f,.66f});
        window(s,s>0 ? -1.05f : .15f,1.92f,{1.15f,.66f});
        // Tail lamps on the corners, blinkers, reflectors, and the lamps in the nose.
        const auto lamp=[&](V3 p,V2 size,Mat m) {plate(g,p+V3{0,-size.x,-size.y},p+V3{0,size.x,-size.y},p+V3{0,size.x,size.y},p+V3{0,-size.x,size.y},p+V3{p.x*9,0,0},m);};
        lamp({-3.534f,s*.90f,.98f},{.09f,.27f},Black);
        lamp({-3.542f,s*.90f,1.13f},{.07f,.09f},TurnLens);
        lamp({-3.542f,s*.90f,.93f},{.07f,.09f},lights ? lit(0xff2a1c,1.4f) : StopLens);
        lamp({-3.542f,s*.90f,.77f},{.07f,.05f},Mirror);
        const V3 head=van.point(van.flat()-.06f,.86f);
        lamp({head.x+.02f,s*(head.y-.10f),.88f},{.17f,.11f},Mirror);
        lamp({head.x+.03f,s*(head.y+.03f),.88f},{.04f,.10f},TurnLens);
        if (detail) continue;
        for (float x:{-3.1f,-.4f,1.2f}) mark(g,{x,s*(CamperHalf+.008f),.52f},{.12f,.05f},TurnLens);
        g.beam({2.62f,s*1.02f,1.30f},{2.70f,s*1.30f,1.34f},.04f,.04f,Plastic);
        g.box({2.72f,s*1.34f,1.42f},{.09f,.20f,.32f},Plastic);
        plate(g,{2.67f,s*1.26f,1.29f},{2.67f,s*1.42f,1.29f},{2.67f,s*1.42f,1.55f},{2.67f,s*1.26f,1.55f},{-9,s*1.3f,1.4f},Mirror);
    }
    // The door with its window, a handle and a step.
    const auto leaf=[&](float x0,float x1,float z0,float z1,float out,Mat m) {const float y=CamperHalf+out; plate(g,{x0,y,z0},{x1,y,z0},{x1,y,z1},{x0,y,z1},{0,99,1},m);};
    leaf(.42f,1.12f,.52f,2.36f,.012f,Gap);
    leaf(.435f,1.105f,.535f,2.345f,.018f,First);
    leaf(.57f,.97f,1.52f,2.16f,.024f,pane);
    g.box({.77f,CamperHalf+.16f,.33f},{.72f,.34f,.05f},Alloy);
    g.box({.51f,CamperHalf+.035f,1.22f},{.05f,.04f,.16f},Plastic);
    // The tail: a window, the bumper and a ladder to the roof.
    const auto rear=[&](float y0,float y1,float z0,float z1,float out,Mat m) {const float x=-3.52f-out; plate(g,{x,y0,z0},{x,y1,z0},{x,y1,z1},{x,y0,z1},{-99,0,1},m);};
    rear(-.80f,.10f,1.62f,2.24f,.012f,Black);
    rear(-.76f,.06f,1.66f,2.20f,.020f,pane);
    g.box({-3.56f,0,.50f},{.12f,2.16f,.18f},Plastic);
    g.box({3.52f,0,.56f},{.22f,1.60f,.18f},Plastic);
    plate(g,{3.628f,-.50f,.72f},{3.628f,.50f,.72f},{3.60f,.50f,1.0f},{3.60f,-.50f,1.0f},{99,0,1},Hollow);
    hood(g.local({-1.2f,0,0}),{.nose=.55f,.tail=-.55f,.half=.40f,.low=2.94f,.high=3.14f,.fore=.10f,.aft=.10f,.roll=.05f},First,1);
    if (!detail) {
        for (float y:{.36f,.74f}) g.beam({-3.60f,y,.95f},{-3.60f,y,3.05f},.03f,.03f,Alloy);
        for (int i=0;i<6;++i) g.beam({-3.60f,.36f,1.1f+.33f*float(i)},{-3.60f,.74f,1.1f+.33f*float(i)},.025f,.025f,Alloy);
        rear(-.27f,.27f,.62f,.74f,.006f,{0xe8f0f2,.4f});
    }
    film(mesh,.42f,home.tail);
    return mesh;
}

// A rail wagon, 13 m long, its middle at the origin. The rails lie .75 m to either side.
constexpr float WagonHalf=1.36f, WagonLow=1.20f, WagonHigh=3.96f, WagonEnd=6.36f;
constexpr Mat Iron=steel(0x4d4742,.62f); // Rusty and worn bright by turns.

// Two stiles and their rungs, on a wall that looks along +X.
void ladder(Geo g,V3 foot,float high,int detail) {
    for (float s:{-1.f,1.f}) g.beam(foot+V3{0,s*.19f,0},foot+V3{0,s*.19f,high},.035f,.035f,Alloy);
    if (!detail) for (float z=.16f;z<high;z+=.31f) g.beam(foot+V3{0,-.19f,z},foot+V3{0,.19f,z},.028f,.028f,Alloy);
}

// Everything below the body: two bogies with their springs, the frame, buffers and couplings, the brake.
void undercarriage(Geo g,float end,int detail) {
    if (detail>1) {
        for (float x:{2.06f-end,end-2.06f}) g.box({x,0,.48f},{2.6f,2.1f,.86f},Tire);
        g.box({0,0,1.06f},{2*end+.18f,2.5f,.28f},Frame);
        return;
    }
    const int sides=detail ? 8 : 12;
    const Mat worn=steel(0xb4b8ba,.24f);
    for (float x:{2.06f-end,end-2.06f}) {
        for (float d:{-.92f,.92f}) {
            for (float s:{-1.f,1.f}) {
                const Geo wheel=g.local({x+d,s*.75f,.51f},s>0 ? 0 : Pi);
                const V2 tread[]{{.46f,.06f},{.46f,-.06f},{.49f,-.09f}}, face[]{{.001f,.045f},{.38f,.035f},{.46f,.06f}}, back[]{{.49f,-.09f},{.001f,-.09f}};
                lathe(wheel,face,sides,Iron);
                if (!detail) {
                    lathe(wheel,tread,sides,worn);
                    lathe(wheel,back,sides,Iron);
                    g.box({x+d,s*1.08f,.52f},{.30f,.24f,.28f},Frame); // The axle box.
                    const V2 lid[]{{.001f,.02f},{.09f,.02f},{.11f,0}};
                    lathe(g.local({x+d,s*1.20f,.52f},s>0 ? 0 : Pi),lid,8,Iron);
                }
            }
            if (!detail) g.tube({x+d,-.7f,.51f},{x+d,.7f,.51f},.075f,Iron,6,false);
        }
        for (float s:{-1.f,1.f}) {
            // The side frame rises over the axle boxes and carries the springs between them.
            g.beam({x-1.18f,s*1.08f,.74f},{x+1.18f,s*1.08f,.74f},.13f,.17f,Frame);
            if (detail) {
                plate(g,{x-.80f,s*1.14f,.70f},{x+.80f,s*1.14f,.70f},{x+.34f,s*1.14f,.28f},{x-.34f,s*1.14f,.28f},{x,99*s,.5f},Frame);
                continue;
            }
            for (float d:{-1.f,1.f}) g.beam({x+d*.72f,s*1.08f,.68f},{x+d*.30f,s*1.08f,.34f},.12f,.12f,Frame);
            g.beam({x-.34f,s*1.08f,.32f},{x+.34f,s*1.08f,.32f},.13f,.10f,Frame);
            for (float d:{-.16f,.16f}) g.tube({x+d,s*1.08f,.36f},{x+d,s*1.08f,.68f},.075f,Iron,7,false);
        }
        g.box({x,0,.86f},{.44f,2.0f,.16f},Frame);
    }
    for (float s:{-1.f,1.f}) {
        g.box({0,s*1.17f,1.06f},{2*end-.02f,.10f,.26f},Frame);
        g.box({0,s*.22f,1.00f},{2*end-.12f,.12f,.30f},Frame);
        g.beam({s*2.6f,-1.05f,.82f},{s*2.6f,1.05f,.82f},.10f,.14f,Frame);
        // Buffers, the hook and its chain, a foot step at every corner.
        g.box({s*end,0,1.06f},{.14f,2.44f,.34f},Frame);
        for (float y:{-.87f,.87f}) {
            g.tube({s*(end+.06f),y,1.06f},{s*(end+.38f),y,1.06f},.11f,Iron,detail ? 4 : 10,false);
            g.tube({s*(end+.38f),y,1.06f},{s*(end+.44f),y,1.06f},.21f,Iron,detail ? 6 : 14);
        }
        if (!detail) {
            g.box({s*(end+.16f),0,1.02f},{.22f,.09f,.13f},Iron);
            g.torus({s*(end+.30f),0,.90f},{0,1,0},.11f,.024f,Iron,10,4);
            g.torus({s*(end+.34f),0,.72f},{1,0,0},.11f,.024f,Iron,10,4);
            g.beam({s*(end+.08f),.36f,1.0f},{s*(end+.22f),.36f,.62f},.045f,.045f,Tire);
        }
        if (!detail) for (float y:{-1.12f,1.12f}) {
            g.box({s*(end-.34f),y,.56f},{.34f,.20f,.035f},Alloy);
            for (float d:{-.15f,.15f}) g.beam({s*(end-.34f)+d,y,.56f},{s*(end-.34f)+d,y,.96f},.028f,.028f,Alloy);
        }
        for (float x:{-3.05f,3.05f}) mark(g,{x,s*1.226f,1.06f},{.24f,.10f},{0xd8b13a,.4f});
    }
    g.tube({-1.6f,-.62f,.80f},{.1f,-.62f,.80f},.19f,Frame,detail ? 6 : 12); // The air tank of the brake.
    g.box({1.3f,.66f,.80f},{.62f,.34f,.30f},Frame);
    if (!detail) g.beam({-2.5f,0,.78f},{2.5f,0,.78f},.045f,.045f,Iron);
}

// Everything but the colors, as with the trailers.
Mesh wagon(Load load,int detail) {
    Mesh mesh;
    Geo g{mesh};
    undercarriage(g,WagonEnd,detail);
    if (load==Load::Tank) {
        constexpr float r=1.29f,z=2.60f;
        const V2 hull[]{{.001f,6.22f},{.62f,6.13f},{1.04f,5.92f},{1.24f,5.66f},{r,5.36f},{r,-5.36f},{1.24f,-5.66f},{1.04f,-5.92f},{.62f,-6.13f},{.001f,-6.22f}};
        const Geo tank=g.local({0,0,z},-Quarter);
        const int sides=detail ? detail>1 ? 10 : 16 : 28;
        lathe(tank,hull,sides,First);
        if (detail>1) {
            film(mesh,WagonLow,-WagonEnd);
            return mesh;
        }
        for (float x:{-5.3f,-2.65f,2.65f,5.3f}) {
            const V2 hoop[]{{r-.004f,x+.07f},{r+.018f,x+.05f},{r+.018f,x-.05f},{r-.004f,x-.07f}}, plain[]{{r+.016f,x+.06f},{r+.016f,x-.06f}};
            lathe(tank,detail ? std::span<const V2>(plain) : hoop,sides,Fold);
        }
        for (float x:{-4.3f,4.3f}) for (float s:{-1.f,1.f}) {
            // Cradles hold it from below.
            g.box({x,s*.86f,1.44f},{.50f,.30f,.52f},Frame);
            g.beam({x,s*.98f,1.32f},{x,s*1.22f,1.96f},.40f,.05f,Frame);
        }
        // The walk on top with its rail, the dome, ladders on both sides and the valve below.
        const float top=z+r;
        g.box({0,0,top+.05f},{4.6f,1.0f,.04f},Alloy);
        for (float x:{-.9f,.9f}) {
            g.tube({x,0,top},{x,0,top+.20f},.30f,First,detail ? 8 : 16);
            if (!detail) for (int i=0;i<6;++i) {const V2 d=dir(Tau*float(i)/6)*.27f; g.box({x+d.x,d.y,top+.215f},{.05f,.05f,.04f},Bright);}
        }
        for (float s:{-1.f,1.f}) {
            const float y=s*(r+.10f);
            for (float d:{-.20f,.20f}) {
                g.beam({d,y,1.15f},{d,y,z+.45f},.035f,.035f,Alloy);
                g.beam({d,y,z+.45f},{d,s*.52f,top+.07f},.035f,.035f,Alloy);
            }
            if (!detail) for (float h=1.36f;h<z+.4f;h+=.30f) g.beam({-.20f,y,h},{.20f,y,h},.028f,.028f,Alloy);
            mark(g,{s*4.92f,s*(r+.012f),2.62f},{.50f,.38f},{0xc8691d,.45f});
            g.tube({0,s*.4f,1.12f},{0,s*1.22f,1.12f},.10f,Alloy,detail ? 6 : 10);
            if (!detail) g.torus({.42f,s*1.24f,1.12f},{0,1,0},.15f,.018f,Mat{0x9b2f26,.45f},14,4);
        }
        film(mesh,WagonLow,-WagonEnd);
        return mesh;
    }
    if (load==Load::Open) {
        constexpr float high=3.02f,in=WagonHalf-.07f,end=WagonEnd-.07f;
        const Mat inner{0x5a4a3f,.86f,.05f};
        for (float s:{-1.f,1.f}) {
            const auto wall=[&](float y,Mat m,float look) {plate(g,{-WagonEnd,s*y,WagonLow},{WagonEnd,s*y,WagonLow},{WagonEnd,s*y,high},{-WagonEnd,s*y,high},{0,s*look,2},m);};
            const auto front=[&](float x,Mat m,float look) {plate(g,{s*x,-WagonHalf,WagonLow},{s*x,WagonHalf,WagonLow},{s*x,WagonHalf,high},{s*x,-WagonHalf,high},{s*look,0,2},m);};
            wall(WagonHalf,First,99);
            front(WagonEnd,First,99);
            wall(in,inner,0);
            front(end,inner,0);
            g.box({0,s*(WagonHalf-.01f),high+.03f},{2*WagonEnd+.10f,.17f,.12f},First);
            g.box({s*(WagonEnd-.01f),0,high+.03f},{.17f,2*WagonHalf-.10f,.12f},First);
            for (int i=0;i<=10;++i) {
                const V3 p{lerp(-6.24f,6.24f,float(i)/10),s*WagonHalf,2.06f};
                if (detail<2) rib(g,p,{.15f,1.72f},.09f,First);
                else mark(g,p+V3{0,s*.02f,0},{.07f,1.72f},Fold);
            }
            if (detail>1) continue;
            for (float y:{-.72f,0.f,.72f}) g.box({s*(WagonEnd+.04f),y,2.06f},{.09f,.14f,1.72f},First);
            if (!detail) {
                // Two low doors to a side, with their hinges and catches.
                for (float x:{-3.1f,3.1f}) {
                    for (float d:{-.56f,.56f}) {
                        rib(g,{x+d,s*(WagonHalf+.004f),1.62f},{.05f,.72f},.03f,Alloy);
                        g.box({x+d,s*(WagonHalf+.05f),1.98f},{.13f,.09f,.08f},Alloy);
                    }
                    rib(g,{x,s*(WagonHalf+.004f),1.99f},{1.02f,.022f},.004f,Hollow);
                }
                ladder(g.local({s*(WagonEnd+.09f),s*1.10f,0},s>0 ? 0 : Pi),{0,0,1.1f},1.9f,detail);
            }
        }
        // What it carries, in two heaps.
        const int along=detail ? detail>1 ? 4 : 8 : 20, across=detail ? 3 : 6;
        const Mat bulk{0xffffff,.9f,0,0,Surface::Rock};
        const auto at=[&](int i,int j) {
            const float u=2*float(i)/float(along)-1,v=2*float(j)/float(across)-1, x=u*end, y=v*in;
            const float rough=detail ? 0 : .09f*(std::sin(5.1f*x+2.3f*y)+std::sin(3.7f*y-2.9f*x+1.f)*.8f);
            return V3{x,y,2.44f+(.62f*sat(std::abs(std::sin(Pi*u))*1.05f)+rough)*(1-.72f*v*v)*(1-u*u*u*u*u*u)};
        };
        const auto first=std::uint32_t(mesh.vertices.size());
        for (int i=0;i<=along;++i) for (int j=0;j<=across;++j) {
            const V3 p=at(i,j),dx=at(std::min(i+1,along),j)-at(std::max(i-1,0),j),dy=at(i,std::min(j+1,across))-at(i,std::max(j-1,0));
            g.vertex(p,unit(cross(dx,dy),Up),{p.x/3,p.y/3},bulk);
        }
        for (int i=0;i<along;++i) for (int j=0;j<across;++j) {
            const auto a=first+std::uint32_t(i*(across+1)+j),b=a+std::uint32_t(across)+1;
            g.face(a,b,b+1);
            g.face(a,b+1,a+1);
        }
        film(mesh,WagonLow,-WagonEnd);
        for (std::size_t i=first;i<mesh.vertices.size();++i) mesh.vertices[i].uv={mesh.vertices[i].p.x/3,mesh.vertices[i].p.y/3};
        return mesh;
    }
    // A closed wagon with one sliding door to a side.
    const Shell b{.nose=WagonEnd,.tail=-WagonEnd,.half=WagonHalf,.low=WagonLow,.high=WagonHigh,.fore=.06f,.aft=.06f,.roll=.34f};
    hood(g,b,First,detail ? 1 : 3);
    for (float s:{-1.f,1.f}) {
        const float wall=s*WagonHalf, mid=.5f*(WagonLow+b.shoulder()), tall=b.shoulder()-WagonLow;
        if (detail>1) {
            for (float x:{-5.95f,-4.75f,-3.55f,-2.35f,-1.44f,1.44f,2.35f,3.55f,4.75f,5.95f}) mark(g,{x,wall+s*.02f,mid},{.07f,tall},Fold);
            continue;
        }
        for (float x:{-5.95f,-4.75f,-3.55f,-2.35f,2.35f,3.55f,4.75f,5.95f}) rib(g,{x,wall,mid},{.13f,tall},.07f,First);
        rib(g,{0,wall,WagonLow+.05f},{2*WagonEnd-.2f,.12f},.085f,First);
        // The door hangs from a rail that reaches as far as it slides.
        g.box({0,s*(WagonHalf+.055f),2.44f},{2.86f,.09f,2.22f},First);
        g.box({1.3f,s*(WagonHalf+.10f),3.62f},{5.6f,.12f,.07f},Frame);
        g.box({1.3f,s*(WagonHalf+.08f),1.27f},{5.6f,.10f,.06f},Frame);
        for (float z:{1.52f,2.44f,3.36f}) rib(g,{0,s*(WagonHalf+.10f),z},{2.7f,.11f},.035f,First);
        for (float x:{-1.36f,1.36f}) rib(g,{x,s*(WagonHalf+.10f),2.44f},{.12f,2.2f},.035f,First);
        for (float x:{-1.44f,1.44f}) rib(g,{x,s*(WagonHalf+.004f),2.44f},{.03f,2.24f},.003f,Hollow);
        g.box({1.16f,s*(WagonHalf+.15f),2.18f},{.07f,.07f,.62f},Alloy);
        if (!detail) {
            for (float x:{-1.05f,1.05f}) {
                g.tube({x,s*(WagonHalf+.10f),3.66f},{x,s*(WagonHalf+.19f),3.66f},.07f,Iron,8);
                g.box({x,s*(WagonHalf+.16f),3.54f},{.09f,.03f,.22f},Iron);
            }
            g.box({1.50f,s*(WagonHalf+.10f),2.18f},{.24f,.07f,.10f},Iron);
            for (float x:{-4.15f,4.15f}) for (int i=0;i<4;++i) rib(g,{x,s*(WagonHalf+.004f),3.24f+.07f*float(i)},{.62f,.045f},.02f,Hollow); // Air slots.
            for (float x:{-3.7f,4.9f}) g.box({x,s*(WagonHalf+.12f),3.66f},{.05f,.10f,.05f},Frame);
        }
        // Ribs across the ends, and a ladder to the roof.
        for (float z:{1.62f,2.34f,3.06f}) g.box({s*(WagonEnd+.035f),0,z},{.08f,2.44f,.15f},First);
        ladder(g.local({s*(WagonEnd+.10f),s*1.02f,0},s>0 ? 0 : Pi),{0,0,1.1f},2.7f,detail);
    }
    if (!detail) for (int i=0;i<=10;++i) {
        // Seams of the roof sheets.
        const float x=lerp(-6.f,6.f,float(i)/10),z=WagonHigh+.014f;
        plate(g,{x-.035f,-1.0f,z},{x+.035f,-1.0f,z},{x+.035f,1.0f,z},{x-.035f,1.0f,z},{x,0,99},Fold);
    }
    film(mesh,WagonLow,-WagonEnd);
    return mesh;
}

// A coach of the night train on the same bogies, 18 m long. The panes come later, since behind each one somebody sleeps or reads.
constexpr float CoachHalf=1.48f, CoachEnd=9.05f, Berth=1.62f; // From one window to the next.
Mesh sleeper(int detail) {
    Mesh mesh;
    Geo g{mesh};
    undercarriage(g,CoachEnd,detail);
    const Shell b{.nose=CoachEnd,.tail=-CoachEnd,.half=CoachHalf,.low=1.02f,.high=4.02f,.fore=.10f,.aft=.10f,.roll=.52f};
    halves(g,[&](Geo h,float) {
        const auto at=columns(b,{},{},detail ? 1 : 3);
        const float heights[]{b.low,b.shoulder(),lerp(b.shoulder(),b.rim(),.33f),lerp(b.shoulder(),b.rim(),.66f),b.rim()};
        sheet(h,at,4,[&](const Column&,int j) {return heights[j];},[&](float s,float t) {return b.point(s,t);},[&](int,int j) {return j ? &Second : &First;});
        lid(h,b,at,Second,.02f);
    });
    for (float s:{-1.f,1.f}) {
        const auto lay=[&](float x,float z,V2 size,float out,Mat m) {mark(g,{x,s*(CoachHalf+out),z},size,m);};
        for (float z:{1.96f,3.27f}) lay(0,z,{2*CoachEnd-.3f,.05f},.006f,lit(0xe0b25a,.8f));
        for (float x:{-8.12f,8.12f}) {
            lay(x,2.20f,{.92f,2.24f},.004f,Hollow);
            lay(x,2.20f,{.86f,2.18f},.010f,Fold);
            if (detail>1) continue;
            lay(x,2.74f,{.50f,.74f},.014f,Smoke);
            for (float d:{-.55f,.55f}) g.beam({x+d,s*(CoachHalf+.06f),1.45f},{x+d,s*(CoachHalf+.06f),2.75f},.032f,.032f,Bright);
            for (float z:{.52f,.82f}) g.box({x,s*1.36f,z},{.84f,.30f,.04f},Alloy);
            if (!detail) g.box({x+.30f,s*(CoachHalf+.04f),2.12f},{.13f,.05f,.04f},Bright);
        }
        if (detail<2) for (int k=0;k<9;++k) {
            const float x=Berth*float(k-4);
            lay(x,2.62f,{1.27f,1.07f},.006f,Alloy);
            lay(x,2.62f,{1.19f,.99f},.010f,Hollow);
            if (!detail) rib(g,{x,s*(CoachHalf+.004f),3.13f},{1.33f,.03f},.035f,Second); // Keeps the rain off the pane.
        }
        // The bellows between two coaches.
        if (detail<2) {
            g.box({s*(CoachEnd+.17f),0,2.12f},{.34f,1.14f,2.20f},Tire);
            if (!detail) for (float d:{.07f,.17f,.27f}) g.box({s*(CoachEnd+d),0,2.12f},{.035f,1.24f,2.30f},Hollow);
        }
    }
    if (detail<2) {
        g.box({-1.6f,0,.74f},{2.8f,2.3f,.54f},Frame);
        g.box({1.9f,0,.72f},{1.7f,2.3f,.46f},Iron);
        for (int i=0;i<6;++i) g.box({-6.5f+2.6f*float(i),0,4.07f},{.62f,.40f,.13f},Second);
    }
    film(mesh,1.02f,-99);
    return mesh;
}

// The hull of a boat. S runs from the stem to the stern, X points to the bow, and the water stands at zero.
struct Lines {
    float length,half,rail,sheer,rake,keel;
    float aft(float s) const {return clamp(s/length,0,1);}
    float top(float s) const {return rail+sheer*std::pow(1-aft(s),3.f);}
    V3 point(float s,float t) const {
        const float u=aft(s),h=sat((t-keel)/(top(s)-keel)), stern=1-.10f*smooth(.8f,1,u);
        const float water=.90f*(1-std::pow(1-sat(u/.58f),1.8f)), above=1-std::pow(1-sat(u/.46f),2.f);
        return {.5f*length-s-rake*(1-h)*std::pow(1-u,3.f),half*stern*lerp(water,above,std::pow(h,1.35f)),t};
    }
};
constexpr Mat Bottom{0x4a211c,.7f}, Waterline{0xe8e6dc,.45f}, Timber{0x8a6a48,.75f}, Decking{0x55655f,.8f};
// Its plates: dark red below the water, a white line on it, a rubber strake, a pale bulwark this high above that, and a deck.
void plates(Geo g,const Lines& hull,float bulwark,float floor,Mat decking,int stations,int detail) {
    std::vector<Column> at;
    for (int i=0;i<=stations;++i) at.push_back({hull.length*std::pow(float(i)/float(stations),1.5f),0});
    halves(g,[&](Geo h,float) {
        const Mat* rows[]{&Bottom,&Waterline,&First,&First,&Tire,&Second};
        sheet(h,at,6,[&](const Column& c,int j) {
            const float top=hull.top(c.s)-bulwark;
            return std::array{hull.keel,.16f*bulwark,.32f*bulwark,lerp(.32f*bulwark,top,.45f),top-.16f*bulwark,top,top+bulwark}[std::size_t(j)];
        },[&](float s,float t) {return hull.point(s,t);},[&](int,int j) {return rows[j];});
        for (std::size_t i=1;i<at.size();++i) {
            const float a=at[i-1].s,b=at[i].s;
            const V3 p=hull.point(a,hull.top(a)),q=hull.point(b,hull.top(b));
            const auto inner=[&](float s,float z) {const V3 v=hull.point(s,z); return V3{v.x,std::max(0.f,v.y-.12f),z};};
            const V3 c=inner(a,p.z),d=inner(b,q.z),e=inner(a,floor),f=inner(b,floor);
            plate(h,{e.x,0,e.z},{f.x,0,f.z},f,e,{e.x,0,99},decking);
            if (detail>1) continue;
            plate(h,p,q,d,c,{p.x,p.y,99},Timber);
            plate(h,c,d,f,e,{c.x,-9,c.z},Second);
        }
        const float s=hull.length,heights[]{hull.keel,.32f*bulwark,hull.top(s)};
        for (int k=0;k<2;++k) {
            const V3 a=hull.point(s,heights[k]),b=hull.point(s,heights[k+1]);
            plate(h,{a.x,0,a.z},a,b,{b.x,0,b.z},{-99,0,1},k ? First : Bottom);
        }
    });
}

// A harbor ferry of any length, 7.7 m wide.
constexpr float Saloon=2.44f, Sundeck=5.30f; // The floor below the bridge and its roof.
constexpr Mat Cabin{0xffc782,.2f,.05f,1.2f}; // The windows of the saloon, until somebody knows the hour.
Mesh harborFerry(float length,int detail) {
    Mesh mesh;
    Geo g{mesh};
    const Lines hull{length,3.86f,2.95f,.75f,2.1f,-1};
    const float bow=.5f*length;
    plates(g,hull,.94f,Saloon-.42f,Decking,detail>1 ? 6 : detail ? 11 : 20,detail);
    // The saloon and the bridge on top of it.
    const auto house=[&](const Shell& b,float sill,float head,std::vector<float> panes,const Mat& pane,int round) {
        halves(g,[&](Geo h,float) {
            std::vector<float> cuts;
            for (float x:panes) cuts.push_back(b.at(x));
            const auto lines=columns(b,cuts,{},round);
            const float heights[]{b.low,sill,head,b.shoulder(),b.rim()};
            sheet(h,lines,4,[&](const Column&,int j) {return heights[j];},[&](float s,float t) {return b.point(s,t);},[&](int i,int j) {
                if (j!=1) return &Second;
                const float s=.5f*(lines[std::size_t(i)].s+lines[std::size_t(i)+1].s);
                if (s<b.side()) return s<b.flat() || detail>1 ? &pane : &Second;
                int before=0;
                for (float cut:cuts) before+=cut<s;
                return s<b.back() && before%2 ? &pane : &Second;
            });
            lid(h,b,lines,Decking,.02f);
        });
    };
    const Shell saloon{.nose=.21f*length,.tail=2.6f-bow,.half=3.24f,.low=detail>1 ? Saloon+.3f : Saloon-.42f,.high=Sundeck,.fore=2.1f,.aft=.35f,.roll=.14f,.turn=.10f,.lean={.35f,0},.from=3.2f};
    std::vector<float> panes;
    const int count=int((saloon.hub()-saloon.tail-2.2f)/1.92f);
    const float first=saloon.hub()-.5f;
    if (detail>1) panes={first,first-1.92f*float(count)};
    else for (int i=0;i<count;++i) if (i!=count/2) panes.insert(panes.end(),{first-1.92f*float(i),first-1.92f*float(i)-1.56f});
    house(saloon,3.38f,4.62f,panes,Cabin,detail>1 ? 1 : detail ? 3 : 6);
    const float helm=saloon.nose-3.8f;
    const Shell bridge{.nose=helm+2.3f,.tail=helm-2.1f,.half=2.36f,.low=Sundeck-.02f,.high=7.72f,.fore=.55f,.aft=.25f,.roll=.10f,.turn=.16f,.lean={-.32f,0},.from=6.2f};
    house(bridge,6.22f,7.34f,{helm+1.6f,helm+.35f,helm+.15f,helm-1.1f},Smoke,detail>1 ? 1 : detail ? 2 : 4);
    hood(g,{.nose=helm+2.95f,.tail=helm-2.3f,.half=2.62f,.low=7.70f,.high=7.88f,.fore=.6f,.aft=.3f,.roll=.05f,.turn=.16f},Second,detail ? 1 : 4);
    // The funnel, the mast and what stands around them.
    const float stack=6.4f-bow;
    hood(g,{.nose=stack+1.35f,.tail=stack-1.35f,.half=.82f,.low=Sundeck-.02f,.high=8.02f,.fore=.6f,.aft=.5f,.roll=.12f,.lean={.75f,-.45f},.from=5.4f},First,detail>1 ? 1 : 3);
    g.tube({helm-1.4f,0,7.86f},{helm-1.75f,0,11.2f},.11f,Alloy,detail ? 4 : 8);
    if (detail>1) {
        film(mesh,.2f,-99);
        return mesh;
    }
    g.box({helm-1.55f,0,9.3f},{.10f,2.3f,.09f},Alloy);
    for (float s:{-1.f,1.f}) {
        const float y=s*saloon.half;
        // A strip of rubber with the tires that keep her off the quay.
        for (int i=0;i<(detail ? 0 : 5);++i) {
            const float a=length*(.30f+.145f*float(i));
            const V3 p=hull.point(a,1.55f);
            g.torus({p.x,s*(p.y+.10f),1.42f},{0,1,0},.36f,.13f,Tire,10,4);
            g.tube({p.x,s*(p.y+.05f),1.8f},{p.x,s*(hull.point(a,2.8f).y+.02f),hull.top(a)-.1f},.02f,Frame,3,false);
        }
        // The door amidships and the frames around the windows.
        const float door=first-1.92f*float(count/2)-.78f;
        mark(g,{door,y+s*.006f,3.36f},{1.42f,2.36f},Hollow);
        mark(g,{door,y+s*.012f,3.36f},{1.32f,2.28f},First);
        mark(g,{door,y+s*.018f,3.98f},{.86f,.72f},Cabin);
        if (!detail) for (int i=0;i<count;++i) if (i!=count/2) {
            const float x=first-1.92f*float(i)-.78f;
            rib(g,{x,y,4.67f},{1.66f,.05f},.05f,Second);
            rib(g,{x,y,3.35f},{1.66f,.05f},.04f,Alloy);
            for (float d:{-.80f,.80f}) rib(g,{x+d,y,4.f},{.05f,1.28f},.03f,Second);
            g.box({x,y-s*.01f,4.f},{.035f,.03f,1.24f},Second);
        }
        // The railing around the sundeck, the benches on it and the rafts beside the funnel.
        const float from=saloon.tail+.15f,to=helm-2.6f;
        const int posts=int((to-from)/1.5f);
        for (float z:detail ? std::vector{.55f,1.05f} : std::vector{.3f,.55f,.8f,1.05f}) {
            const float r=z>1 ? .032f : .018f;
            g.beam({from,s*3.08f,Sundeck+z},{to,s*3.08f,Sundeck+z},2*r,2*r,Second);
            if (s>0) g.beam({from,-3.08f,Sundeck+z},{from,3.08f,Sundeck+z},2*r,2*r,Second);
        }
        for (int i=0;i<=posts;++i) g.beam({lerp(from,to,float(i)/float(posts)),s*3.08f,Sundeck},{lerp(from,to,float(i)/float(posts)),s*3.08f,Sundeck+1.05f},.04f,.04f,Second);
        for (float x=stack+2.6f;x<to-1.1f;x+=1.55f) {
            g.box({x,s*1.45f,Sundeck+.44f},{.42f,2.1f,.06f},Timber);
            g.box({x-.24f,s*1.45f,Sundeck+.76f},{.06f,2.1f,.36f},Timber);
            if (!detail) for (float d:{-.8f,.8f}) g.box({x,s*1.45f+d,Sundeck+.21f},{.36f,.06f,.42f},Alloy);
        }
        for (float d:{-.75f,.75f}) {
            const V3 raft{stack+d,s*2.35f,Sundeck+.62f};
            g.tube(raft-V3{.52f,0,0},raft+V3{.52f,0,0},.32f,Waterline,detail ? 6 : 12);
            if (!detail) for (float e:{-.28f,.28f}) {
                g.tube(raft+V3{e-.03f,0,0},raft+V3{e+.03f,0,0},.335f,Frame,12,false);
                g.box(raft+V3{e,0,-.44f},{.07f,.62f,.36f},Alloy);
            }
        }
        // Lamps by the rules of the road at sea.
        g.box({helm+1.9f,s*2.54f,8.f},{.5f,.10f,.26f},Frame);
        g.box({helm+1.9f,s*2.62f,8.f},{.24f,.10f,.17f},lit(s<0 ? 0x62e6ae : 0xff3828,5));
        // The band on the funnel, and on the bow an anchor in its pocket.
        rib(g,{stack-.05f,s*.82f,7.25f},{1.5f,.34f},.03f,Second);
        if (detail) continue;
        const V3 hawse=hull.point(2.6f,2.05f);
        g.box({hawse.x,s*(hawse.y+.02f),2.0f},{.5f,.10f,.5f},Hollow);
        g.beam({hawse.x,s*(hawse.y+.10f),2.2f},{hawse.x,s*(hawse.y+.06f),1.55f},.09f,.07f,Frame);
        g.beam({hawse.x-.26f,s*(hawse.y+.09f),1.66f},{hawse.x+.26f,s*(hawse.y+.09f),1.66f},.08f,.08f,Frame);
        g.torus({helm-2.62f+.5f,s*2.40f,5.95f},{0,1,0},.31f,.07f,{0xe0562a,.6f},10,4);
        for (float x:{bow-4.4f,1.5f-bow}) for (float d:{-.16f,.16f}) g.tube({x+d,s*(x>0 ? 1.0f : 2.7f),Saloon-.42f},{x+d,s*(x>0 ? 1.0f : 2.7f),Saloon+.06f},.075f,Frame,8);
    }
    // The way up to the sundeck, the windlass and a flag at the stern.
    g.beam({stack-1.9f,0,Saloon-.4f},{stack-.2f,0,Sundeck},.9f,.08f,Alloy);
    g.box({bow-3.4f,0,Saloon-.12f},{.7f,.9f,.6f},Frame);
    g.tube({helm-1.5f,0,7.88f},{helm-1.5f,0,8.35f},.16f,Second,detail ? 5 : 10);
    g.tube({.4f-bow,0,2.9f},{-.25f-bow,0,5.1f},.03f,Second,5);
    if (!detail) {
        g.quad({-.05f-bow,.012f,4.35f},{-1.25f-bow,.05f,4.12f},{-1.32f-bow,.05f,4.82f},{-.22f-bow,.012f,5.0f},First);
        g.quad({-.22f-bow,-.012f,5.0f},{-1.32f-bow,-.02f,4.82f},{-1.25f-bow,-.02f,4.12f},{-.05f-bow,-.012f,4.35f},First);
        for (float x:{helm+1.4f,helm+.8f}) g.beam({x,-.9f,7.9f},{x+.45f,-.9f,7.98f},.10f,.12f,Bright); // Horns.
        for (int i=0;i<5;++i) traveller(g.local({stack+3.1f+1.55f*float(i*7%5),i%2 ? 2.5f : -2.6f,Sundeck},1.3f*float(i)),unsigned(i*37+11),true);
    }
    film(mesh,.2f,-99);
    return mesh;
}

// A motor launch of 14.6 m out of the water, with her screw and her rudder.
Mesh motorLaunch(int detail) {
    Mesh mesh;
    Geo g{mesh};
    const Lines hull{14.6f,2.35f,1.62f,.85f,1.5f,-.55f};
    plates(g,hull,.42f,1.36f,Timber,detail>1 ? 4 : detail ? 8 : 16,detail);
    const Shell cabin{.nose=3.3f,.tail=-2.6f,.half=1.62f,.low=1.30f,.high=3.22f,.fore=.80f,.aft=.15f,.roll=.10f,.turn=.16f,.lean={.52f,0},.from=1.95f};
    halves(g,[&](Geo h,float) {
        const auto at=columns(cabin,{cabin.at(1.85f),cabin.at(.45f),cabin.at(.30f),cabin.at(-1.05f),cabin.at(-1.20f),cabin.at(-2.35f)},{},detail>1 ? 1 : detail ? 2 : 5);
        const float heights[]{cabin.low,2.12f,2.92f,cabin.shoulder(),cabin.rim()};
        sheet(h,at,4,[&](const Column&,int j) {return heights[j];},[&](float s,float t) {return cabin.point(s,t);},[&](int i,int j) {
            const float s=.5f*(at[std::size_t(i)].s+at[std::size_t(i)+1].s),x=cabin.hub()+cabin.side()-s;
            const bool pane=s<cabin.flat()-.05f || (s>cabin.side() && s<cabin.back() && x<1.85f && x>-2.35f && !(x<.45f && x>.30f) && !(x<-1.05f && x>-1.20f));
            return j==1 && pane ? &Smoke : &Second;
        });
        lid(h,cabin,at,Second,.03f);
    });
    if (detail>1) {
        film(mesh,.1f,-99);
        return mesh;
    }
    // The open cockpit behind the cabin, the rail around the foredeck and the lamps.
    g.box({-5.9f,0,1.62f},{.62f,3.2f,.50f},Cloth);
    g.box({-6.22f,0,1.98f},{.16f,3.2f,.50f},Cloth);
    g.box({-4.1f,0,1.56f},{1.1f,1.2f,.40f},Second);
    g.tube({-.6f,0,3.24f},{-.9f,0,4.5f},.05f,Alloy,detail ? 4 : 8);
    g.box({-.9f,0,4.56f},{.12f,.12f,.14f},lit(0xfff1ce,2));
    for (float s:{-1.f,1.f}) {
        V3 last{};
        for (int i=0;i<=(detail ? 3 : 6);++i) {
            const float a=lerp(.35f,5.6f,float(i)/(detail ? 3.f : 6.f));
            V3 p=hull.point(a,hull.top(a));
            p.y=s*std::max(.02f,p.y-.10f);
            const V3 rail=p+Up*.62f;
            g.tube(p,rail,.018f,Bright,detail ? 3 : 6,false);
            if (i) g.tube(last,rail,.022f,Bright,detail ? 3 : 6,false);
            last=rail;
        }
        g.box({1.9f,s*1.63f,2.98f},{.16f,.06f,.08f},lit(s<0 ? 0x62e6ae : 0xff3828,3));
        if (detail) continue;
        for (float x:{-5.2f,-1.6f,2.2f}) {
            const V3 p=hull.point(7.3f-x,1.f);
            g.tube({p.x,s*(p.y+.12f),.42f},{p.x,s*(p.y+.14f),1.12f},.13f,Waterline,10); // Fenders.
        }
        for (float x:{-6.7f,4.6f}) g.box({x,s*(x>0 ? .75f : 1.8f),1.92f},{.34f,.06f,.07f},Bright);
        rib(g,{.4f,s*1.62f,2.02f},{5.2f,.05f},.03f,Timber);
    }
    g.box({5.1f,0,1.62f},{.5f,.4f,.3f},Bright); // The windlass.
    g.tube({-5.4f,0,-.30f},{-6.9f,0,-.52f},.05f,Alloy,8);
    for (int k=0;k<4;++k) {
        const V2 d=dir(Quarter*float(k)+.4f);
        const V3 hub{-6.95f,0,-.53f},tip=hub+V3{0,d.x*.36f,d.y*.36f},wide{.10f,-d.y*.13f,d.x*.13f};
        g.quad(hub-wide*.4f,tip-wide,tip+wide,hub+wide*.4f,steel(0xb08a4a,.35f));
        g.quad(hub+wide*.4f,tip+wide,tip-wide,hub-wide*.4f,steel(0xb08a4a,.35f));
    }
    g.box({-7.35f,0,-.42f},{.52f,.06f,.95f},Bottom);
    film(mesh,.1f,-99);
    return mesh;
}

Mesh rescueBoat(int detail) {
    Mesh mesh;
    Geo g{mesh};
    const Lines hull{8.6f,1.22f,1.02f,.14f,1.1f,0};
    plates(g,hull,.10f,.94f,Second,detail>1 ? 4 : detail ? 6 : 12,2);
    hood(g,{.nose=2.6f,.tail=-4.0f,.half=.94f,.low=.94f,.high=2.05f,.fore=.9f,.aft=.75f,.roll=.42f,.lean={.32f,.25f},.from=.98f},First,detail>1 ? 1 : detail ? 2 : 5);
    if (detail>1) return mesh;
    hood(g,{.nose=-2.0f,.tail=-3.2f,.half=.52f,.low=1.98f,.high=2.42f,.fore=.3f,.aft=.2f,.roll=.12f},First,detail ? 1 : 3); // The helm.
    for (float s:{-1.f,1.f}) {
        for (int k=0;k<4;++k) mark(g,{-2.6f+1.15f*float(k),s*.946f,1.38f},{.52f,.24f},Smoke);
        if (!detail) for (int k=0;k<14;++k) { // The grab line.
            const auto hold=[&](int i) {
                const V3 p=hull.point(1.6f+.45f*float(i),i%2 ? .58f : .78f);
                return V3{p.x,s*(p.y+.03f),p.z};
            };
            g.beam(hold(k),hold(k+1),.025f,.025f,Second);
        }
    }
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
    if (detail>2) {
        const float high=tall ? 4.18f : 2.90f;
        g.box({-.5f*BusLength,0,.8f},{BusLength-.2f,2*BusHalf,1.f},{coat.first,.5f});
        g.box({-.5f*BusLength,0,.5f*(1.3f+high)},{BusLength-.3f,2*BusHalf-.06f,high-1.3f},lights ? Mat{0x5d6256,.4f,0,.2f} : Mat{0x3f464a,.35f});
        return;
    }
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
    if (detail>2) {
        const float high=load==Load::Flat ? 1.4f : TrailerHigh;
        g.box({.5f*(Trailer.x+Trailer.y),0,.5f*(TrailerLow+high)},{Trailer.y-Trailer.x,2*TrailerHalf,high-TrailerLow},{mixColor(color,0x6d665b,.2f),.6f});
        g.box({Trailer.x+2.4f,0,.55f},{4.f,2.2f,1.f},Tire);
        return;
    }
    stamp(g,once<15>(std::size_t(int(load)*3+detail),[&] {return semi(load,detail);}),color,0xcfd1cd,wear);
    if (load==Load::Flat) return;
    const bool tank=load==Load::Tank;
    for (float s:{1.f,-1.f}) words(g,{-2.2f,s*(tank ? 1.19f : TrailerHalf+.016f),tank ? 2.36f : 2.75f},{0,s,0},name,tank ? .62f : 1.05f,lettering(color));
}

void freightWagon(Geo g,Load load,RGB color,unsigned seed,int detail) {
    if (both(g,detail,[&](Geo at,int level) {freightWagon(at,load,color,seed,level);})) return;
    const std::size_t kind=load==Load::Tank ? 1 : load==Load::Open ? 2 : 0;
    const auto start=g.mesh.vertices.size();
    stamp(g,once<9>(kind*3+std::size_t(detail),[&] {return wagon(load,detail);}),color,color,.72f+.5f*float(seed>>10&255)/255);
    constexpr RGB bulk[]{0x24262a,0x7d776c,0x8a6f4b,0x4a3a31}; // Coal, gravel, sand and ore.
    if (load==Load::Open) for (auto& v:std::span(g.mesh.vertices).subspan(start)) if (v.mat.surface==Surface::Rock) v.mat.color=bulk[seed>>18&3];
    const char number[]{'K','R',' ',char('1'+seed%9),char('0'+(seed>>6)%10),char('0'+(seed>>12)%10),char('0'+(seed>>20)%10)};
    const float y=load==Load::Tank ? 1.31f : WagonHalf+.012f, z=load==Load::Tank ? 2.62f : load==Load::Open ? 2.62f : 2.72f;
    dull(g,start);
    const Mat ink=faded(color);
    for (float s:{1.f,-1.f}) {
        // Between the ribs.
        words(g,{s*(load==Load::Open ? -3.74f : -3.55f),s*y,z},{0,s,0},"KILN RAIL",load==Load::Tank ? .46f : .40f,ink);
        if (detail>1) continue;
        const float x=load==Load::Open ? 3.12f : load==Load::Tank ? 3.9f : 4.15f;
        words(g,{s*x,s*y,z},{0,s,0},{number,std::size(number)},.24f,ink);
        if (!detail) words(g,{s*x,s*y,z-.32f},{0,s,0},"LOAD 62 T",.12f,ink);
    }
}

void container(Geo g,float length,RGB color,unsigned open,V2 glow,std::string_view name,unsigned seed,int detail) {
    if (both(g,detail,[&](Geo at,int level) {container(at,length,color,open,glow,name,seed,level);})) return;
    const bool large=length>9;
    const float wear=.35f+.65f*float(seed>>7&255)/255;
    const auto start=g.mesh.vertices.size();
    for (int i=0;i<5;++i) if (open>>i&1)
        stamp(boxWall(g,i,length),once<24>(std::size_t(detail+3*(int(Faces[i])+(large ? 4 : 0))),[&] {
            Mesh mesh;
            boxFace({mesh},Faces[i],large ? 12.2f : 6.06f,BoxHigh,detail);
            film(mesh,0,-99);
            return mesh;
        }),color,color,wear);
    dull(g,start);
    const Mat ink=faded(color);
    const char number[]{char('A'+seed%23),char('A'+(seed>>5)%23),'K','U',' ',char('0'+(seed>>9)%10),char('0'+(seed>>12)%10),char('0'+(seed>>15)%10),char('0'+(seed>>18)%10),char('0'+(seed>>21)%10),char('0'+(seed>>24)%10)};
    const std::string_view id{number,std::size(number)};
    for (int i=0;i<3;++i) if (open>>i&1) {
        const Geo wall=boxWall(g,i,length);
        const auto say=[&](V2 p,std::string_view line,float height) {words(wall,{p.x,.006f,p.y},{0,1,0},line,height,ink);};
        if (i<2) {
            if (!name.empty()) say({0,1.38f},name,large ? 1.f : .62f);
            if (detail<2) say({-.5f*length+1.05f,2.22f},id,.15f);
        } else if (!detail) {
            say({-.55f,2.26f},id,.11f);
            say({-.55f,2.10f},large ? "45G1" : "22G1",.09f);
            say({-.55f,1.68f},"MAX 30480 KG",.06f);
            say({-.55f,1.59f},large ? "TARE 3860 KG" : "TARE 2230 KG",.06f);
        }
    }
    for (auto& v:std::span(g.mesh.vertices).subspan(start)) v.mat.glow=std::max(v.mat.glow,lerp(glow.x,glow.y,sat((v.p.z-g.frame.origin.z)/BoxHigh)));
}

void sleeperCoach(Geo g,unsigned seed,int detail) {
    if (both(g,detail,[&](Geo at,int level) {sleeperCoach(at,seed,level);})) return;
    const auto start=g.mesh.vertices.size();
    stamp(g,once<3>(std::size_t(detail),[&] {return sleeper(detail);}),0x1f2f5c,0xe9dfc6,.45f);
    for (float s:{-1.f,1.f}) {
        const float y=s*(CoachHalf+.014f);
        for (int k=0;k<9;++k) {
            const unsigned who=mixBits(seed+unsigned(k+(s>0 ? 40 : 0)));
            const float x=Berth*float(k-4);
            const float drawn=who%4 ? .95f*(who&16 ? 1.f : .55f) : 0; // How far down the blind is.
            if (drawn<.9f) mark(g,{x,y,2.62f},{1.15f,.95f},who&32 ? lit(0xffc87c,1.1f) : Smoke);
            if (drawn>0) mark(g,{x,y+s*.004f,3.095f-.5f*drawn},{1.15f,drawn},lit(0xffd59a,1.4f));
        }
        words(g,{0,s*(CoachHalf+.008f),1.60f},{0,s,0},"NIGHT SLEEPER",.40f,lit(0xf2e3bb,1.4f));
    }
    // The lamps of the platform stop short of the roof.
    for (auto& v:std::span(g.mesh.vertices).subspan(start)) v.mat.glow=std::max(v.mat.glow,.28f*sat((3.6f-(v.p.z-g.frame.origin.z))/2.6f));
}

void ferryBoat(Geo g,int size,RGB color,std::string_view name,float daylight,int detail) {
    constexpr float Lengths[]{28,38,46};
    const auto start=g.mesh.vertices.size();
    stamp(g,once<9>(std::size_t(size*3+detail),[&] {return harborFerry(Lengths[size],detail);}),color,0xe6e3d6,.55f);
    // By day her windows are dark glass, at night the saloon is lit.
    const Mat pane=daylight>.5f ? Smoke : lit(Cabin.color,1.2f);
    for (auto& v:std::span(g.mesh.vertices).subspan(start)) if (v.mat.color==Cabin.color) v.mat=pane;
    const float helm=.21f*Lengths[size]-3.8f;
    sides(g,{helm,3.255f,4.90f},"HARBOR LINE",.34f,lettering(0xe6e3d6),detail);
    if (detail) return;
    for (float s:{-1.f,1.f}) words(g,{helm,s*2.375f,5.80f},{0,s,0},name,.36f,lettering(0xe6e3d6));
    words(g,{-.5f*Lengths[size]-.02f,0,1.55f},{-1,0,0},name,.55f,lettering(color));
}

void motorBoat(Geo g,RGB color,int detail) {
    stamp(g,once<3>(std::size_t(detail),[&] {return motorLaunch(detail);}),color,0xe6e3d6,.4f);
}

void lifeboat(Geo g,int detail) {
    stamp(g,once<3>(std::size_t(detail),[&] {return rescueBoat(detail);}),0xe8651f,0xe6e3d6,.15f);
}

void truckCab(Geo g,RGB color,unsigned seed,bool coupled,int detail) {
    if (detail>2) return g.box({6.2f,0,1.95f},{2.1f,2.4f,2.9f},{color,.5f});
    if (both(g,detail,[&](Geo at,int level) {truckCab(at,color,seed,coupled,level);})) return;
    stamp(g,once<6>(std::size_t(detail+(coupled ? 3 : 0)),[&] {return cab(coupled,detail);}),color,color,.35f+.6f*float(seed>>14&255)/255);
}

void motorhome(Geo g,RGB color,unsigned seed,int detail) {
    if (both(g,detail,[&](Geo at,int level) {motorhome(at,color,seed,level);})) return;
    const bool lights=seed%4;
    if (detail>1) {
        const Mat body{seed%5==0 ? 0xc9c2aeu : 0xe9e6ddu,.42f,.1f};
        g.box({-1.f,0,1.65f},{5.04f,2.3f,2.6f},body);
        g.box({2.3f,0,2.5f},{1.6f,2.2f,.9f},body);
        g.box({2.5f,0,.95f},{2.2f,2.1f,1.1f},body);
        for (float s:{1.f,-1.f}) {
            mark(g,{-1.f,s*1.16f,1.13f},{5.f,.24f},{color,.5f});
            mark(g,{-1.2f,s*1.16f,1.92f},{3.2f,.60f},lights ? lit(0xffd79c,.6f) : Smoke);
        }
        return;
    }
    stamp(g,once<4>(std::size_t(detail*2+lights),[&] {return camper(lights,detail);}),seed%5==0 ? 0xc9c2ae : 0xe9e6dd,color,.25f+.5f*float(seed>>14&255)/255);
    if (detail) return;
    const char plate[]{char('B'+seed%7),char('K'+(seed>>3)%6),' ',char('1'+(seed>>6)%9),char('0'+(seed>>10)%10),char('0'+(seed>>13)%10)};
    g.text({-3.53f,0,.68f},{0,1,0},Up,{plate,sizeof plate},.10f,Mat{0x182936});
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

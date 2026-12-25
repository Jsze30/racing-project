#include "NSStreetBody.h"
#include <mutex>

namespace night {
namespace {
constexpr float Quarter=.5f*Pi;
constexpr float Edge=.034f; // Radius of the rolled top edge of the sides.
constexpr Mat Plastic{0x1b1e21,.62f,.05f};
constexpr Mat Black{0x0b0d0f,.30f,.2f}; // Gloss trim around the glass.
constexpr Mat Hollow{0x0a0b0d,.92f};
constexpr Mat Bright=steel(0xc9ced1,.20f);
constexpr Mat Coat{0xffffff,.19f,.30f,0,Surface::Paint};
constexpr Mat Panel{0xe4e5e0,.34f,.05f,0,Surface::Paint}; // A cargo box keeps its own white.
constexpr Mat Smoke{0x10181f,.16f,.04f,.05f,Surface::Glass}; // A window from afar.
constexpr Mat clear(std::uint8_t dark) {
    Mat m{0x0c1412,.05f,0,0,Surface::Pane};
    m.shelter=dark;
    return m;
}
constexpr Mat Window=clear(92), Shaded=clear(176), Cover=clear(18);
constexpr Mat Lining{0x1b1c1e,.88f}, Cloth{0x2b2c2f,.92f}, Dash{0x141517,.70f};

template<std::size_t N>
float curve(float x,const std::array<V2,N>& stations) {
    if (x<=stations.front().x) return stations.front().y;
    if (x>=stations.back().x) return stations.back().y;
    std::size_t i=0;
    while (x>stations[i+1].x) ++i;
    const auto slope=[&](std::size_t k) {return (stations[k+1].y-stations[k].y)/(stations[k+1].x-stations[k].x);};
    const auto tangent=[&](std::size_t k) {
        if (k==0) return slope(0);
        if (k==N-1) return slope(N-2);
        const float a=slope(k-1),b=slope(k);
        return a*b<=0 ? 0.f : 2*a*b/(a+b);
    };
    const float d=stations[i+1].x-stations[i].x,t=(x-stations[i].x)/d;
    return lerp(stations[i].y,stations[i+1].y,t*t*(3-2*t))+d*t*(1-t)*lerp(tangent(i),-tangent(i+1),t);
}

struct Column {float s,low;}; // A line from the sill to the top edge, and where it starts above a wheel.

// The surfaces of one body. S runs along the plan from the middle of the nose over the right side to the middle of the tail.
struct Hull {
    const StreetBody& b;
    const StreetChassis& c=streetChassis[b.style];
    float reach=c.length-c.axle;        // From an axle to its end of the car.
    float arch=c.radius+.052f;
    float middle=0,foreFoot=0,foreHead=0,aftFoot=0,aftHead=0; // The cabin's plan, seen from its middle.
    float end=2*Quarter+2*c.axle;

    explicit Hull(const StreetBody& body) : b(body) {
        middle=b.middle;
        foreFoot=b.screen.x-middle; foreHead=b.screen.y-middle;
        aftFoot=middle-b.rearScreen.x; aftHead=middle-b.rearScreen.y;
    }
    // A corner between a circle and a square. X and Y are shares of its reach.
    static V2 corner(float angle,float n) {
        const V2 d=dir(angle);
        return d*std::pow(std::pow(std::abs(d.x),n)+std::pow(std::abs(d.y),n),-1/n);
    }
    static float other(float share,float n) {return std::pow(std::max(0.f,1-std::pow(sat(share),n)),1/n);}
    V2 plan(float s,V2* normal=nullptr) const {
        if (s>=Quarter && s<=Quarter+2*c.axle) {
            if (normal) *normal={0,1};
            return {c.axle-(s-Quarter),c.width};
        }
        const bool front=s<Quarter;
        const float angle=front ? s : end-s, sign=front ? 1.f : -1.f;
        const V2 p=corner(clamp(angle,0,Quarter),b.square);
        if (normal) *normal=unit(V2{sign*std::pow(std::max(0.f,p.x),b.square-1)/reach,std::pow(std::max(0.f,p.y),b.square-1)/c.width});
        return {sign*(c.axle+p.x*reach),p.y*c.width};
    }
    float at(float x) const { // Where the plan passes a station.
        if (std::abs(x)<=c.axle) return Quarter+c.axle-x;
        const float share=(std::abs(x)-c.axle)/reach;
        const float angle=std::atan2(other(share,b.square),share);
        return x>0 ? angle : end-angle;
    }
    float across(float y,bool rear) const { // Where it passes a distance from the center line, at one end.
        const float angle=std::atan2(y/c.width,other(y/c.width,b.square));
        return rear ? end-angle : angle;
    }
    // Hood and deck, and the edge around them. Side is the share of the half width.
    float deckHeight(float x,float side) const {
        const float high=curve(x,b.rail), center=std::max(high,x>middle ? curve(x,b.hood) : curve(x,b.deck));
        return lerp(center,high,std::pow(sat(side),2.3f));
    }
    float top(float s) const {
        const V2 p=plan(s);
        return deckHeight(p.x,p.y/c.width);
    }
    // How far the sheet lies inside the plan at a height.
    float inset(float s,float z) const {
        V2 n;
        const V2 p=plan(s,&n);
        const float high=top(s);
        z=std::min(z,high);
        const float up=sat((z-b.waist)/(high-b.waist)), down=sat((b.waist-z)/(b.waist-b.sill));
        // The fenders stand out around the wheels.
        const float hub=std::abs(std::abs(p.x)-c.axle), ring=len(V2{hub,z-c.radius})-arch;
        const float line=seam(s,4), above=sat((z-line)/std::max(.01f,seam(s,5)-line)); // The shoulder runs from lamp to lamp.
        const float side=(.050f*std::pow(up,1.7f)+.020f*std::sin(Pi*sat(down*1.25f)))*lerp(.25f,1.f,smooth(-.05f,.30f,ring))+b.tuck*smooth(.60f,1.f,down)
                        +.015f*above;
        const float fore=smooth(.12f,.80f,n.x), aft=smooth(.12f,.80f,-n.x);
        float d=lerp(lerp(side,curve(z,b.front),fore),curve(z,b.rear),aft);
        const float rolled=z-(high-Edge);
        if (rolled>0) d+=Edge-std::sqrt(std::max(0.f,Edge*Edge-rolled*rolled));
        return std::max(0.f,d);
    }
    V3 wall(float s,float z) const {
        V2 n;
        const V2 p=plan(s,&n);
        z=std::min(z,top(s));
        return {p-n*inset(s,z),z};
    }
    // The seams change their height from the nose along the side to the tail.
    float seam(float s,int j) const {
        const float x=plan(s).x;
        const float fore=smooth(c.axle+.34f,c.length-.20f,x), aft=smooth(c.axle+.34f,c.length-.20f,-x);
        return lerp(lerp(b.flank[j],b.nose[j],fore),b.tail[j],aft);
    }
    // From the top edge of the side to the center line: hood, deck and the shelf below the glass.
    V3 lid(float s,float t) const {
        const V2 p=plan(s);
        const V3 edge=wall(s,9);
        return {edge.x,edge.y*(1-t),deckHeight(p.x,p.y/c.width*(1-t))};
    }
    // The cabin. A is 0 in the middle of the windshield, a quarter turn at the side and a half turn at the rear window.
    // U is 0 at the foot, 1 where the roof starts to roll over and 2 where it is level.
    V2 cabinPlan(float a,float u) const {
        const float v=sat(u), bulge=std::sin(Pi*v);
        const V2 p=corner(a,b.round);
        const float ext=p.x>0 ? lerp(foreFoot,foreHead,v)+.030f*bulge : lerp(aftFoot,aftHead,v)+.022f*bulge;
        const float roll=u>1 ? 1-std::cos((u-1)*Quarter) : 0.f;
        return {middle+p.x*(ext-.075f*roll),p.y*(lerp(b.house.x,b.house.y,v)+.016f*bulge-.075f*roll)};
    }
    float ceilingHeight(V2 p) const {return curve(p.x,b.roof)-b.crown*std::pow(std::abs(p.y)/b.house.y,2.2f);}
    V3 cabin(float a,float u) const {
        const V2 p=cabinPlan(a,u), foot=cabinPlan(a,0);
        const float low=deckHeight(foot.x,foot.y/(c.width-.07f))-.012f, head=ceilingHeight(cabinPlan(a,1))-.050f;
        return {p,u<=1 ? lerp(low,head,u) : lerp(head,ceilingHeight(p),std::sin((u-1)*Quarter))};
    }
    V3 ceiling(float a,float t) const {
        const V2 edge=cabinPlan(a,2), p{edge.x,edge.y*(1-t)};
        return {p,ceilingHeight(p)};
    }
    float angleAt(float x) const { // Of a station at the foot of the side glass.
        const float share=x>middle ? (x-middle)/foreFoot : (middle-x)/aftFoot;
        const float a=std::atan2(other(share,b.round),share);
        return x>middle ? a : Pi-a;
    }
};

// A smooth surface over a grid. Every cell has its own finish, or is left open. Neighbours with one finish share their corners.
// One row of cells may be a ledge, with a hard edge above and below.
template<class Level,class Surface,class Finish>
void sheet(Geo g,std::span<const Column> columns,int rows,Level level,Surface surface,Finish finish,int ledge=-9) {
    const int n=int(columns.size());
    const auto cell=[&](int i,int j) {return std::size_t(i*(rows+1)+j);};
    std::vector<float> heights(cell(n,0));
    for (int i=0;i<n;++i) for (int j=0;j<=rows;++j) heights[cell(i,j)]=level(columns[i],j);
    struct Weld {Mat m; int side; std::vector<int> at;}; // Below, on or above the ledge.
    std::vector<Weld> welds;
    const auto corner=[&](int i,int j,const Mat& m,int row) {
        const int part=ledge<0 ? 0 : (row>ledge)-(row<ledge);
        auto weld=std::find_if(welds.begin(),welds.end(),[&](const Weld& w) {
            return w.side==part && w.m.color==m.color && w.m.surface==m.surface && w.m.rough==m.rough && w.m.glow==m.glow;});
        if (weld==welds.end()) {
            welds.push_back({m,part,std::vector<int>(heights.size(),-1)});
            weld=welds.end()-1;
        }
        int& index=weld->at[cell(i,j)];
        if (index<0) {
            const float s=columns[i].s,z=heights[cell(i,j)];
            constexpr float e=.003f;
            // At a hard edge only its own side counts.
            const bool edge=j==ledge || j==ledge+1, below=edge && row<j;
            const V3 along=surface(s+e,z)-surface(s-e,z), up=surface(s,below ? z : z+e)-surface(s,edge && !below ? z : z-e);
            index=int(g.vertex(surface(s,z),cross(unit(along),unit(up)),{1,0},m));
        }
        return std::uint32_t(index);
    };
    for (int i=0;i+1<n;++i) {
        if (columns[i+1].s-columns[i].s<1.e-5f) continue;
        for (int j=0;j<rows;++j) {
            const bool left=heights[cell(i,j+1)]-heights[cell(i,j)]>1.e-5f, right=heights[cell(i+1,j+1)]-heights[cell(i+1,j)]>1.e-5f;
            if (!left && !right) continue;
            const Mat* m=finish(i,j);
            if (!m) continue;
            const auto a=corner(i,j,*m,j),b=corner(i+1,j,*m,j);
            if (right) g.face(a,b,corner(i+1,j+1,*m,j));
            if (left) g.face(a,corner(i+1,j+1,*m,j),corner(i,j+1,*m,j));
        }
    }
}

// A flat piece whose lit side looks toward a point.
void plate(Geo g,V3 a,V3 b,V3 c,V3 d,V3 toward,Mat m) {
    if (dot(cross(b-a,c-a)+cross(c-a,d-a),toward-a)<0) g.quad(d,c,b,a,m);
    else g.quad(a,b,c,d,m);
}

// A strip behind a lamp glass between two corners in its U and V.
void lens(Geo g,const StreetSocket& socket,float side,V2 low,V2 high,float depth,Mat m) {
    const auto at=[&](float u,float v) {
        const V3 p=socket.at(u,v,depth);
        return V3{p.x,u<=-1 ? 0.f : side*p.y,p.z}; // Both halves of a light bar meet in the middle.
    };
    const int parts=std::max(1,int(std::ceil((high.x-low.x)/.17f)));
    const V3 toward=at(.5f,.5f)-V3{socket.inward.x,side*socket.inward.y,0}*9.f;
    for (int i=0;i<parts;++i) {
        const float a=lerp(low.x,high.x,float(i)/float(parts)),b=lerp(low.x,high.x,float(i+1)/float(parts));
        plate(g,at(a,low.y),at(b,low.y),at(b,high.y),at(a,high.y),toward,m);
    }
}

V3 plateAt(const Hull& hull,bool rear) {
    const float z=rear ? hull.b.plate : lerp(hull.seam(0,2),hull.seam(0,3),.5f), s=rear ? -1.f : 1.f;
    float x=-9; // Clear of the sheet, which may lean out below or above.
    for (float dz:{-.067f,0.f,.067f}) x=std::max(x,s*hull.wall(rear ? hull.end : 0,z+dz).x);
    return {s*(x+.012f),0,z};
}

// Everything on the right half, and what the left half mirrors.
struct Builder {
    const StreetBody& b;
    const int detail;
    const Hull hull{b};
    const StreetChassis& c=hull.c;
    Mesh half{};
    Geo g{half};
    std::vector<Column> columns{},posts{};
    float lampIn=0,lampOut=0,stopIn=0,stopOut=0; // Along the plan.

    static constexpr int Rows=8;
    enum Row {Low,DuctLow,DuctHigh,Bumper,LampLow,LampHigh,Rolling,Rolled,High};

    Builder(const StreetBody& body,int level) : b(body),detail(level) {
        lampIn=hull.across(b.lamp.x,false); lampOut=hull.at(b.lamp.y);
        stopIn=hull.across(b.stop.x,true); stopOut=hull.at(b.stop.y);
        plan();
    }
    float gap() const {return detail ? .008f : .0055f;}
    float foreDoor() const {return c.axle-hull.arch-.085f;}
    float aftDoor() const {return -c.axle+hull.arch*.80f;}
    std::array<float,3> cuts() const {return {foreDoor(),b.posts[1],b.end==Tail::Hatch || b.end==Tail::Boot ? aftDoor() : 9.f};}
    bool cut(float s) const {
        for (float x:cuts()) if (x<9 && std::abs(s-hull.at(x))<gap()) return true;
        return false;
    }

    // Stations with a reason, then as many between them as the curve needs.
    void plan() {
        std::vector<float> marks{0,lampIn,lampOut,stopIn,stopOut,hull.end};
        if (b.face!=Nose::Plain) marks.push_back(hull.across(b.openings.x,false));
        if (b.openings.y>0 && detail<3) marks.push_back(hull.across(b.openings.y,false));
        if (detail<2) for (float x:cuts()) if (x<9) for (float side:{-gap(),gap()}) marks.push_back(hull.at(x)+side);
        if (detail<3) for (float sign:{-1.f,1.f}) for (float near:{hull.arch+.09f,-hull.arch-.09f}) marks.push_back(hull.at(sign*c.axle+near));
        std::sort(marks.begin(),marks.end());
        const int around=detail==0 ? 16 : detail==1 ? 10 : detail==2 ? 6 : 4;
        const auto add=[&](float s) {
            const float x=hull.plan(s).x;
            if (std::abs(std::abs(x)-c.axle)<hull.arch+.004f) return;
            if (!columns.empty() && s-columns.back().s<.0015f) return;
            columns.push_back({s,-1});
        };
        const auto wheel=[&](float axle) {
            for (int k=0;k<=around;++k) {
                const V2 d=dir(Pi*float(k)/float(around));
                const float s=hull.at(axle+hull.arch*d.x);
                if (k==0) columns.push_back({s,-1});
                columns.push_back({s,c.radius+hull.arch*std::max(0.f,d.y)});
                if (k==around) columns.push_back({s,-1});
            }
        };
        const float turn=detail==0 ? .105f : detail==1 ? .20f : detail==2 ? .42f : 1.f, run=detail==0 ? .24f : detail==1 ? .5f : 1.6f;
        bool first=false,second=false;
        for (std::size_t i=0;i<marks.size();++i) {
            const auto pass=[&](float s) {
                if (!first && s>hull.at(c.axle)) {wheel(c.axle); first=true;}
                if (!second && s>hull.at(-c.axle)) {wheel(-c.axle); second=true;}
                add(s);
            };
            pass(marks[i]);
            if (i+1==marks.size()) break;
            const bool side=marks[i]>Quarter-.02f && marks[i+1]<Quarter+2*c.axle+.02f;
            const int parts=std::max(1,int(std::ceil((marks[i+1]-marks[i])/(side ? run : turn)-.02f)));
            for (int k=1;k<parts;++k) pass(lerp(marks[i],marks[i+1],float(k)/float(parts)));
        }
    }
    float floor(const Column& at) const {return at.low<0 ? hull.seam(at.s,Low) : at.low;}
    float level(const Column& at,int j) const {
        const float high=hull.top(at.s), low=floor(at);
        const float z=j==Low ? low : j<Rolling ? hull.seam(at.s,j) : j==Rolling ? high-Edge : j==Rolled ? high-.3f*Edge : high;
        return clamp(z,low,j<Rolling ? high-Edge : high);
    }
    bool within(int i,float from,float to) const {
        const float s=.5f*(columns[i].s+columns[i+1].s);
        return s>from && s<to;
    }
    void sides() {
        const float grille=b.face==Nose::Plain ? -1 : hull.across(b.openings.x,false), duct=b.openings.y>0 ? hull.across(b.openings.y,false) : -1;
        const Mat* band=b.bumper==Bumper::Chrome ? &Bright : b.bumper==Bumper::Plastic ? &Plastic : &Coat;
        const auto finish=[&](int i,int j) -> const Mat* {
            const float s=.5f*(columns[i].s+columns[i+1].s);
            if (j==LampLow && s>lampIn && s<lampOut) return &Cover;
            if (j==LampLow && ((s>stopOut && s<stopIn) || s<grille)) return nullptr;
            if (j==DuctLow && s<duct) return nullptr;
            if (j>=DuctLow && cut(s)) return &Gap;
            if (j==Low) return &Plastic;
            if (j<=DuctHigh && std::abs(hull.plan(s).x)>c.axle+hull.arch+.02f) return j==DuctLow && b.bumper==Bumper::Chrome ? &Coat : band;
            return &Coat;
        };
        if (detail<2) sheet(g,columns,Rows,[&](const Column& at,int j) {return level(at,j);},[&](float s,float z) {return hull.wall(s,z);},finish,LampLow);
        else if (detail>=3) {
            constexpr int rows[]{Low,LampLow,LampHigh,High};
            sheet(g,columns,3,[&](const Column& at,int j) {return level(at,rows[j]);},[&](float s,float z) {return hull.wall(s,z);},[&](int i,int j) -> const Mat* {
                static constexpr Mat red{0x7d1218,.3f}, white{0x8f989d,.2f,.4f};
                return j==1 && within(i,lampIn,lampOut) ? &white : j==1 && within(i,stopOut,stopIn) ? &red : j==1 && within(i,-1,grille) ? &Plastic : &Coat;
            });
        } else {
            constexpr int rows[]{Low,DuctLow,Bumper,LampLow,LampHigh,High};
            const auto plain=[&](int i,int j) -> const Mat* {
                if (j==3 && (within(i,lampIn,lampOut) || within(i,stopOut,stopIn))) return nullptr;
                if (j==3 && within(i,-1,grille)) return &Plastic;
                return j==0 ? &Plastic : j==1 && std::abs(hull.plan(columns[std::size_t(i)].s).x)>c.axle+hull.arch ? band : &Coat;
            };
            sheet(g,columns,5,[&](const Column& at,int j) {return level(at,rows[j]);},[&](float s,float z) {return hull.wall(s,z);},plain,3);
        }
    }
    // A box behind an opening in the side, with its back toward the car.
    void pocket(float from,float to,int low,int high,float depth,Mat wall,Mat back) {
        std::vector<Column> line;
        for (const Column& at:columns) if (at.low<0 && at.s>from-.001f && at.s<to+.001f) line.push_back(at);
        if (line.size()<2) return;
        const auto point=[&](const Column& at,int j) {return hull.wall(at.s,level(at,j));};
        V3 out{};
        for (const Column& at:line) {
            V2 n;
            hull.plan(at.s,&n);
            out+=V3{n,0};
        }
        // Straight in from the end of the car, so that both ends of a lamp stay open to the road.
        out=unit(out+V3{out.x,0,0});
        const V3 in=out*-depth;
        const auto inside=[&](const Column& at) {return .5f*(point(at,low)+point(at,high))+in*.5f;};
        const auto side=[&](V3 a,V3 d,V3 toward) {plate(g,a,d,d+in,a+in,toward,wall);};
        for (std::size_t i=0;i+1<line.size();++i) {
            side(point(line[i],low),point(line[i+1],low),inside(line[i]));
            side(point(line[i],high),point(line[i+1],high),inside(line[i]));
            const V3 a=point(line[i],low)+in;
            plate(g,a,point(line[i+1],low)+in,point(line[i+1],high)+in,point(line[i],high)+in,a+out*9.f,back);
        }
        if (from>.001f) side(point(line.front(),low),point(line.front(),high),inside(line.back()));
        side(point(line.back(),low),point(line.back(),high),inside(line.front()));
    }
    void openings() {
        if (detail>=3) return;
        constexpr Mat housing{0x15181b,.35f,.3f}, chrome=steel(0x59626a,.25f);
        pocket(lampIn,lampOut,LampLow,LampHigh,.055f,detail<2 ? chrome : housing,housing);
        pocket(stopOut,stopIn,LampLow,LampHigh,.018f,{0x3a0a0e,.3f},{0x6e1016,.18f});
        if (detail>=2) return;
        if (b.face!=Nose::Plain) {
            const float edge=hull.across(b.openings.x,false);
            pocket(0,edge,LampLow,LampHigh,.05f,Plastic,Hollow);
            bars(edge);
        }
        if (b.openings.y>0) pocket(0,hull.across(b.openings.y,false),DuctLow,DuctHigh,.08f,Plastic,Hollow);
    }
    void bowls() {
        if (detail>=2) return;
        const auto& lamps=streetLamps(int(&b-streetBodies().data()));
        streetOptic(g,lamps.head,b.head,false,1,1.30f,.050f,steel(0xaab2b8,.22f));
        streetOptic(g,lamps.head,b.head,false,1,1.f,.046f,{0xcfd8dd,.08f,.3f});
        streetBlinker(g,lamps.head,1,.040f,{0x8a4a12,.2f});
        streetOptic(g,lamps.stop,b.back,true,1,1.f,.006f,{0x93141c,.12f});
        streetBlinker(g,lamps.stop,1,.006f,{0x9a4d14,.15f});
        for (int k=0;k<7;++k) lens(g,lamps.stop,1,{.07f+.105f*float(k),.05f},{.085f+.105f*float(k),.95f},.004f,{0x4c0b11,.25f});
        // The reversing lamp sits below the red ones.
        if (b.back==Optic::Stack) lens(g,lamps.stop,1,{.10f,.36f},{.80f,.48f},.006f,{0xc3c9cb,.15f});
    }
    void bars(float edge) {
        const bool bright=b.bumper==Bumper::Chrome || b.face==Nose::Bars;
        const int count=bright ? 5 : 4;
        const float low=hull.seam(0,LampLow),high=hull.seam(0,LampHigh);
        for (int k=0;k<count;++k) {
            // Dark bars hang below a bright one.
            const Mat& m=bright || k==count-1 ? Bright : Black;
            const float z=k==count-1 && !bright ? high-.012f : lerp(low,high,(k+.5f)/count), thick=(high-low)/float(count)*.17f;
            std::vector<Column> line;
            for (const Column& at:columns) if (at.s<=edge+.001f) line.push_back(at);
            for (std::size_t i=0;i+1<line.size();++i) {
                const auto at=[&](const Column& column,float dz,float in) {return hull.wall(column.s,z+dz)-V3{in,0,0};};
                const Column &p=line[i],&q=line[i+1];
                g.quad(at(p,-thick,.012f),at(q,-thick,.012f),at(q,thick,.008f),at(p,thick,.008f),m);
                g.quad(at(p,thick,.008f),at(q,thick,.008f),at(q,thick,.045f),at(p,thick,.045f),m);
            }
        }
    }
    void arches() {
        if (detail>=3) { // Only the dark behind the wheel.
            for (float axle:{c.axle,-c.axle}) {
                const float r=hull.arch+.02f, y=c.width-.20f, low=b.sill;
                g.quad({axle+r,y,low},{axle-r,y,low},{axle-r,y,c.radius+hull.arch},{axle+r,y,c.radius+hull.arch},Hollow);
            }
            return;
        }
        const int around=detail==0 ? 16 : detail==1 ? 10 : 6;
        const Mat lip=b.clad ? Plastic : Coat;
        const float wide=b.clad ? .062f : .026f, deep=c.width-.46f;
        for (float axle:{c.axle,-c.axle}) {
            std::vector<std::array<V3,5>> rings;
            for (int k=-1;k<=around+1;++k) {
                const V2 d=k<0 ? V2{1,0} : k>around ? V2{-1,0} : dir(Pi*float(k)/float(around));
                const bool foot=k<0 || k>around;
                const auto on=[&](float r,float out) {
                    const float x=axle+r*d.x, s=hull.at(x);
                    V2 n;
                    hull.plan(s,&n);
                    const float z=foot ? hull.seam(s,Low) : c.radius+r*d.y;
                    return hull.wall(s,z)+V3{n*out,0};
                };
                const float broad=foot ? .2f*wide : wide*smooth(-.1f,.45f,d.y)+.2f*wide;
                const V3 rim=on(hull.arch-.004f,.007f), edge=on(hull.arch+broad,.0f), crown=on(hull.arch+.35f*broad,foot ? .007f : .011f);
                rings.push_back({edge,crown,rim,{rim.x,rim.y-.045f,rim.z},{rim.x,deep,rim.z}});
            }
            for (std::size_t k=0;k+1<rings.size();++k) {
                const auto &p=rings[k],&q=rings[k+1];
                const V3 hub{axle,c.width,c.radius};
                const bool low=std::max(p[0].z,q[0].z)<b.flank[1]+.05f; // Down there it is as dark as the sill.
                if (detail<2) for (int i=0;i<2;++i) plate(g,p[i],q[i],q[i+1],p[i+1],V3{p[i].x,3,p[i].z}+(p[i]-hub)*.4f,low ? Plastic : lip);
                plate(g,p[2],q[2],q[3],p[3],hub,detail<2 && !low ? lip : Hollow);
                plate(g,p[3],q[3],q[4],p[4],hub,Hollow);
                // The inner wall of the well.
                const V3 foot{axle,deep,hull.seam(hull.at(axle+hull.arch),Low)};
                plate(g,p[4],q[4],foot,foot,{axle,3,c.radius},Hollow);
            }
        }
    }
    // What a lifted or a rolled car shows.
    void floor() {
        if (detail>=3) return;
        const float deep=c.width-.46f;
        for (std::size_t i=0;i+1<columns.size();++i) {
            const Column &p=columns[i],&q=columns[i+1];
            if (q.s-p.s<1.e-5f) continue;
            const auto at=[&](const Column& k) {
                V3 v=hull.wall(k.s,floor(k));
                if (k.low>=0) v={v.x,deep,hull.seam(k.s,Low)};
                return v;
            };
            const V3 a=at(p),d=at(q);
            plate(g,a,d,{d.x,0,d.z-.02f},{a.x,0,a.z-.02f},{a.x,.2f,-9},Hollow);
        }
    }
    // Where the lid ends and the shelf beside the cabin begins.
    float shoulder(bool rear) const {
        const float share=Hull::other(.93f,b.round);
        return hull.middle+(rear ? -hull.aftFoot : hull.foreFoot)*share;
    }
    void lids(bool open,Geo* cover) {
        const float from=hull.at(shoulder(false)), to=hull.at(shoulder(true));
        std::vector<Column> front,side,back;
        for (const Column& at:columns) {
            if (at.low>=0) {
                if (at.s<from || at.s>to) (at.s<from ? front : back).push_back(at);
                else side.push_back(at);
                continue;
            }
            (at.s<from ? front : at.s>to ? back : side).push_back(at);
        }
        front.push_back({from,-1}); side.insert(side.begin(),{from,-1}); side.push_back({to,-1}); back.insert(back.begin(),{to,-1});
        const auto surface=[&](float s,float t) {return hull.lid(s,t);};
        const float steps[]{0,.05f,.0575f,.2f,.42f,.7f,1}, plain[]{0,.055f,.066f,.4f,1}, far[]{0,.5f,1}, flat[]{0,1};
        const std::span<const float> t=detail==0 ? std::span<const float>(steps) : detail==1 ? std::span<const float>(plain) : detail==2 ? std::span<const float>(far) : std::span<const float>(flat);
        const int rows=int(t.size())-1;
        const auto grid=[&](Geo out,const std::vector<Column>& line,auto finish) {
            sheet(out,line,rows,[&](const Column&,int j) {return t[std::size_t(j)];},surface,finish);
        };
        grid(g,front,[&](int,int j) -> const Mat* {return detail<2 && j==1 ? &Gap : open && j>1 ? nullptr : &Coat;});
        if (cover) grid(*cover,front,[&](int,int j) -> const Mat* {return j>1 ? &Coat : nullptr;});
        if (b.end==Tail::Bed) bed(back);
        else grid(g,back,[&](int,int j) -> const Mat* {return detail<2 && j==1 && b.end==Tail::Boot ? &Gap : &Coat;});
        const float inner[]{0,.5f,1};
        sheet(g,side,detail<2 ? 2 : 1,[&](const Column& at,int j) {
            const V3 edge=hull.lid(at.s,0);
            const float share=edge.x>hull.middle ? (edge.x-hull.middle)/hull.foreFoot : (hull.middle-edge.x)/hull.aftFoot;
            const float y=b.house.x*Hull::other(share,b.round)-.03f;
            return std::max(.001f,1-y/edge.y)*(detail<2 ? inner[j] : float(j));
        },surface,[&](int,int) {return &Coat;});
    }
    float screenEdge() const {return std::atan2(.90f,Hull::other(.90f,b.round));}
    void cabin() {
        const float front=screenEdge(), back=Pi-std::atan2(.87f,Hull::other(.87f,b.round));
        const float fore=hull.angleAt(b.posts[2]), aft=hull.angleAt(b.posts[0]), door=hull.angleAt(b.posts[1]), extra=b.posts[3] ? hull.angleAt(b.posts[3]) : 9.f;
        const float post=detail ? .030f : .026f;
        std::vector<float> marks{0,front,fore,aft,back,Pi,door-post,door+post};
        if (detail<2) {marks.push_back(front-.035f); marks.push_back(back+.04f); marks.push_back(fore+.02f); marks.push_back(aft-.02f);}
        if (extra<9) {marks.push_back(extra-post); marks.push_back(extra+post);}
        std::sort(marks.begin(),marks.end());
        const float turn=detail==0 ? .13f : detail==1 ? .26f : detail==2 ? .8f : 2.f;
        posts.clear();
        for (std::size_t i=0;i<marks.size();++i) {
            posts.push_back({marks[i],0});
            if (i+1==marks.size()) break;
            const int parts=std::max(1,int(std::ceil((marks[i+1]-marks[i])/turn-.02f)));
            for (int k=1;k<parts;++k) posts.push_back({lerp(marks[i],marks[i+1],float(k)/float(parts)),0});
        }
        const float fine[]{0,.035f,.075f,.35f,.65f,.93f,1,1.25f,1.6f,2}, mid[]{0,.06f,.94f,1,1.5f,2}, far[]{0,.06f,.94f,2};
        const std::span<const float> u=detail==0 ? std::span<const float>(fine) : detail==1 ? std::span<const float>(mid) : std::span<const float>(far);
        const Mat& upper=b.twoTone ? Black : Coat;
        const Mat& seal=b.bumper==Bumper::Chrome ? Bright : Black;
        const float lowest=detail==0 ? .075f : .06f, highest=detail==0 ? .93f : .94f;
        sheet(g,posts,int(u.size())-1,[&](const Column&,int j) {return u[std::size_t(j)];},[&](float a,float v) {return hull.cabin(a,v);},
              [&](int i,int j) -> const Mat* {
            const float a=.5f*(posts[std::size_t(i)].s+posts[std::size_t(i)+1].s), v=.5f*(u[std::size_t(j)]+u[std::size_t(j)+1]);
            if (v>1) return &upper;
            const bool window=v>lowest && v<highest;
            // The rear of most cars is tinted darker.
            const Mat& Pane=detail>=2 ? Smoke : a>door && b.rim!=Rim::Steel && b.extra!=Extra::Cab && b.extra!=Extra::Shuttle ? Shaded : Window;
            if (a<front) return window && (detail>=2 || a<front-.035f)  ? &Pane : &Black;
            if (a>back && (b.end==Tail::Box || b.extra==Extra::Livery)) return &upper;
            if (a>back) return window && (detail>=2 || a>back+.04f)  ? &Pane : &Black;
            if (a<fore || a>aft) return v<lowest*.5f ? &seal : &upper;
            if (v<lowest*.5f) return &seal;
            if (std::abs(a-door)<post || std::abs(a-extra)<post) return &Black;
            if (detail<2 && (a<fore+.02f || a>aft-.02f)) return &Black;
            return window  ? &Pane : &Black;
        });
        const float across[]{0,.12f,.35f,.65f,1}, plain[]{0,.4f,1}, flat[]{0,1};
        const std::span<const float> t=detail==0 ? std::span<const float>(across) : detail==1 ? std::span<const float>(plain) : std::span<const float>(flat);
        sheet(g,posts,int(t.size())-1,[&](const Column&,int j) {return t[std::size_t(j)];},[&](float a,float v) {return hull.ceiling(a,v);},
              [&](int,int) {return &upper;});
    }
    // Where the driver sits, on the floor of the cabin. The seats stand on a shelf below the windows.
    V3 seat() const {
        const float x=b.posts[1]+.20f;
        return {x,.37f*c.width/.90f,hull.deckHeight(x,.9f)-.34f};
    }
    float headrest(float x) const {return std::min(hull.ceilingHeight({x,.3f})-.21f,hull.deckHeight(x,.9f)+.46f);}
    void chair(float x,float y,float wide,float base) {
        const float top=headrest(x), lean=.20f*(top-base);
        const V3 low{x+.05f,0,base}, high{x+.05f-lean,0,top-.17f};
        const auto slab=[&](V3 a,V3 d,float w0,float w1,float thick) { // A cushion that narrows upward.
            const V3 up=unit(d-a), out=cross(V3{0,1,0},up)*thick;
            const auto at=[&](V3 p,float side,float w,float o) {return V3{p.x,y+side*w,p.z}+out*o;};
            for (float o:{-1.f,1.f}) plate(g,at(a,-1,w0,o),at(a,1,w0,o),at(d,1,w1,o),at(d,-1,w1,o),(a+d)*.5f+V3{0,y,0}+out*(o*9),Cloth);
            for (float side:{-1.f,1.f}) plate(g,at(a,side,w0,-1),at(a,side,w0,1),at(d,side,w1,1),at(d,side,w1,-1),V3{a.x,y+side*9,a.z},Cloth);
            plate(g,at(d,-1,w1,-1),at(d,1,w1,-1),at(d,1,w1,1),at(d,-1,w1,1),d+up*9.f,Cloth);
        };
        slab(low,high,wide,wide*.86f,.060f);
        const float step=wide>.4f ? .33f : 0;
        for (float side:{-1.f,1.f}) {
            if (!step && side>0) break;
            const float was=y;
            y+=side*step;
            slab({high.x-.005f,0,high.z+.02f},{high.x-.02f,0,top},.125f,.105f,.045f);
            y=was;
        }
    }
    // What one sees through the windows, down to a hand below them.
    void interior() {
        if (detail>=2) return;
        const V3 place=seat();
        const bool cab=b.extra==Extra::Livery || b.end==Tail::Box, two=cab || b.end==Tail::Bed;
        const float rear=cab ? b.posts[0]-.06f : b.rearScreen.x+.02f;
        const auto rim=[&](float a) {const V3 p=hull.cabin(a,.01f); return V3{std::max(p.x,rear),std::max(0.f,p.y-.02f),p.z};};
        for (std::size_t i=0;i+1<posts.size();++i) {
            const V3 p=rim(posts[i].s),q=rim(posts[i+1].s), a{p.x,p.y,place.z},d{q.x,q.y,place.z}, center{place.x,0,place.z+.2f};
            if (len2(p-q)<1.e-6f) continue;
            plate(g,p,q,d,a,center,Lining);
            plate(g,a,d,{d.x,0,d.z},{a.x,0,a.z},{place.x,0,9},Lining);
        }
        if (cab) plate(g,{rear,0,place.z},{rear,b.house.x-.02f,place.z},{rear,b.house.y,hull.ceilingHeight({rear,0})-.06f},{rear,0,hull.ceilingHeight({rear,0})-.03f},{9,0,1},Lining);
        // The dashboard follows the glass, lies on the end of the hood below it and rolls down toward the seats.
        const auto shelf=[&](float y,float x) {return V3{x,y,hull.deckHeight(x,y/c.width)+.014f};};
        const auto foot=[&](float y,bool aft) {
            const float share=std::min(y/b.house.x,.999f), x=Hull::other(share,b.round);
            return hull.middle+(aft ? .034f-hull.aftFoot*x : hull.foreFoot*x-.034f);
        };
        const float across[]{0,.30f,.52f,.64f,b.house.x-.11f}, front=std::min(shoulder(false)-.04f,b.screen.x-.30f);
        const int strips=int(std::size(across))-1;
        for (int i=0;i<strips;++i) {
            const V3 toward{front,0,9}, seat{place.x-1,0,place.z};
            const float y0=across[i],y1=across[i+1];
            const auto edge=[&](float y,float back,float down) {const float x=std::min(front,foot(y,false))-back; return V3{x,y,shelf(y,std::max(x,front)).z-down};};
            plate(g,shelf(y0,foot(y0,false)),shelf(y1,foot(y1,false)),edge(y1,0,0),edge(y0,0,0),toward,Dash);
            plate(g,edge(y0,0,0),edge(y1,0,0),edge(y1,.06f,.05f),edge(y0,.06f,.05f),seat+V3{0,0,3},Dash);
            plate(g,edge(y0,.06f,.05f),edge(y1,.06f,.05f),edge(y1,.02f,.40f),edge(y0,.02f,.40f),seat,Dash);
        }
        chair(place.x,place.y,.235f,place.z);
        if (b.extra==Extra::Shuttle) for (float x:{-.35f,-1.05f,-1.75f}) chair(x,.44f,.30f,place.z);
        else if (!two) {
            const float x=std::max(b.rearScreen.y+.02f,-c.axle+.36f);
            chair(x,0,.56f,place.z);
            for (int i=0;i<strips;++i) {
                const float y0=across[i],y1=across[i+1],end=x-.12f;
                const auto at=[&](float y,float t) {return shelf(y,lerp(std::min(end,foot(y,true)),end,t));};
                for (float t:{0.f,.4f}) plate(g,at(y0,t),at(y1,t),at(y1,t>0 ? 1.f : .4f),at(y0,t>0 ? 1.f : .4f),{x,0,9},Dash);
            }
        }
    }
    void mirror() {
        const V3 foot=hull.cabin(hull.angleAt(b.posts[2]-.05f),.10f);
        const V3 center=foot+V3{-.02f,.165f,.055f};
        if (detail>=2) return;
        g.beam(foot+V3{0,-.02f,0},center+V3{.01f,-.05f,-.045f},.05f,.022f,Plastic);
        const int sides=detail ? 8 : 12,rings=detail ? 4 : 6;
        // A shell with a flat back that holds the glass.
        std::vector<std::uint32_t> last;
        for (int i=0;i<=rings;++i) {
            const float v=float(i)/float(rings), r=std::sqrt(std::max(0.f,1-std::pow(v,2.6f)));
            std::vector<std::uint32_t> now;
            for (int k=0;k<=sides;++k) {
                const V2 d=Hull::corner(Tau*float(k)/float(sides),3.2f);
                const V3 p=center+V3{.095f*v-.03f,.108f*d.x*r,.068f*d.y*r-.004f*v};
                now.push_back(g.vertex(p,V3{.25f+v,d.x*.9f,d.y*1.2f},{1,0},Coat));
                if (i && k) {g.face(last[std::size_t(k)-1],last[std::size_t(k)],now.back()); g.face(last[std::size_t(k)-1],now.back(),now[std::size_t(k)-1]);}
            }
            last=now;
        }
        const auto disc=[&](float grow,float x,Mat m) {
            const auto start=g.vertex(center+V3{x,0,0},{-1,0,0},{},m);
            for (int k=0;k<=sides;++k) {
                const V2 d=Hull::corner(Tau*float(k)/float(sides),3.2f);
                g.vertex(center+V3{x,.108f*d.x*grow,.068f*d.y*grow},{-1,0,0},{},m);
                if (k) g.face(start,start+std::uint32_t(k)+1,start+std::uint32_t(k));
            }
        };
        disc(1,-.030f,Plastic);
        disc(.9f,-.032f,{0x7f8f9a,.04f,.9f});
    }
    void handles() {
        if (detail>=2) return;
        for (float x:{b.posts[1]+.10f,aftDoor()+.10f}) {
            if (x<b.posts[0] || (x<b.posts[1] && cuts()[2]>=9)) continue;
            const float s=hull.at(x), z=lerp(b.waist,hull.top(s),b.extra==Extra::Cab && b.bumper==Bumper::Chrome ? .2f : .52f);
            const V3 p=hull.wall(s,z);
            if (!detail) patch(hull.at(x+.155f),hull.at(x+.015f),z-.026f,z+.024f,.0015f,Gap);
            g.box(p+V3{.085f,.012f,0},{.19f,.016f,.024f},b.bumper==Bumper::Chrome ? Bright : Coat);
        }
    }
    // A piece of sheet that follows the side, from one place on the plan to another.
    void patch(float from,float to,float low,float high,float out,Mat m) {
        const int parts=std::max(1,int(std::ceil((to-from)/.16f)));
        const auto at=[&](float s,float z) {
            V2 n;
            hull.plan(s,&n);
            return hull.wall(s,z)+V3{n*out,0};
        };
        for (int i=0;i<parts;++i) {
            const float s=lerp(from,to,float(i)/float(parts)),e=lerp(from,to,float(i+1)/float(parts));
            g.quad(at(s,low),at(e,low),at(e,high),at(s,high),m);
        }
    }
    void seams() {
        if (detail>=2) return;
        const auto line=[&](float from,float to,int seam) { // Along a seam, where the sheet has its stations.
            for (std::size_t i=0;i+1<columns.size();++i) {
                const float s=columns[i].s,e=columns[i+1].s;
                if (s<from || e>to || columns[i].low>=0 || columns[i+1].low>=0 || e-s<1.e-5f) continue;
                const float z=hull.seam(s,seam),y=hull.seam(e,seam);
                V2 n;
                hull.plan(s,&n);
                const V3 out{n*.0015f,0}, a=hull.wall(s,z-.005f)+out, d=hull.wall(e,y-.005f)+out;
                g.quad(a,d,hull.wall(e,y+.005f)+out,hull.wall(s,z+.005f)+out,Gap);
            }
        };
        line(lampOut-.001f,hull.at(c.axle+hull.arch-.01f),LampLow);
        line(hull.at(-c.axle-hull.arch+.01f),hull.end+.001f,Bumper);
        if (b.end==Tail::Hatch || b.end==Tail::Boot) for (int low:{int(Bumper),int(LampHigh)})
            patch(stopIn-.005f,stopIn+.005f,hull.seam(stopIn,low),low==Bumper ? hull.seam(stopIn,LampLow) : hull.top(stopIn)-.006f,.0015f,Gap);
        // The old ones have a strip along the doors.
        if (b.rim==Rim::Steel && b.style!=1) {
            const float z=lerp(b.flank[2],b.flank[3],.6f);
            const Mat& strip=b.bumper==Bumper::Chrome ? Bright : Plastic;
            patch(hull.at(foreDoor())+.012f,hull.at(b.posts[1])-.012f,z-.018f,z+.018f,.008f,strip);
            patch(hull.at(b.posts[1])+.012f,hull.at(aftDoor())-.012f,z-.018f,z+.018f,.008f,strip);
        }
        // Reflectors low on the rear corners.
        if (b.end!=Tail::Box) {
            const float s=hull.across(.60f*c.width,true),z=lerp(hull.seam(s,DuctLow),hull.seam(s,DuctHigh),.55f);
            patch(s-.09f,s+.05f,z-.018f,z+.018f,.009f,{0x8f1922,.19f});
        }
    }
    void bed(const std::vector<Column>& back) {
        const float wide=c.width-.14f, end=-c.length+.13f, front=b.rearScreen.x-.05f, bottom=.74f, high=hull.top(hull.at(front));
        const auto inner=[&](V3 p) {return V3{clamp(p.x,end,front),std::min(p.y,wide),p.z+.002f};};
        for (std::size_t i=0;i+1<back.size();++i) {
            const V3 p=hull.lid(back[i].s,0),q=hull.lid(back[i+1].s,0),a=inner(p),d=inner(q);
            g.quad(p,q,d,a,Coat);
            const V3 center{.5f*(end+front),0,.9f};
            plate(g,a,d,{d.x,d.y,bottom},{a.x,a.y,bottom},center,Plastic);
        }
        const V3 center{.5f*(end+front),0,1.f};
        plate(g,{end,0,bottom},{front,0,bottom},{front,wide,bottom},{end,wide,bottom},center,Plastic);
        plate(g,{front,0,bottom},{front,wide,bottom},{front,wide,high},{front,0,high},center,Plastic);
        plate(g,{front,0,high},{front,wide,high},{front+.3f,wide+.04f,high},{front+.3f,0,high},{front,0,9},Coat);
        if (detail>=2) return;
        for (int i=0;i<5;++i) g.box({.5f*(end+front),.09f+.15f*float(i),bottom+.006f},{front-end-.06f,.05f,.012f},Mat{0x24282b,.6f});
        g.box({front-.20f,.33f,high-.06f},{.34f,.66f,.22f},Mat{0x3a4045,.4f,.6f}); // Tool chest.
    }
    void extras() {
        const Mat tube{0x15181a,.45f,.4f};
        if (b.extra==Extra::Rails) {
            const float x0=b.rearScreen.y+.22f,x1=b.screen.y-.12f,y=b.house.y-.045f;
            const auto rail=[&](float x) {return V3{x,y,hull.ceilingHeight({x,y})+.040f};};
            for (int i=0;i<3;++i) g.beam(rail(lerp(x0,x1,float(i)/3)),rail(lerp(x0,x1,float(i+1)/3)),.028f,.020f,tube);
            if (detail<2) for (float x:{x0,.5f*(x0+x1),x1}) g.beam(rail(x),rail(x)-V3{0,0,.05f},.06f,.026f,tube);
        }
        if (b.extra==Extra::Rack) {
            const float y=c.width-.085f,z=c.roof-.035f,x0=-c.length+.22f,x1=b.screen.y-.05f;
            g.beam({x0,y,z},{x1,y,z},.045f,.035f,tube);
            for (float x:{x0+.16f,b.rearScreen.x-.14f}) g.beam({x,y,1.10f},{x,y,z},.055f,.055f,tube);
            for (float x:{x0+.02f,x0+.16f,b.rearScreen.x-.14f,x1-.02f}) g.beam({x,0,z},{x,y,z},.045f,.035f,tube);
            g.beam({x0+.3f,.30f,z+.03f},{x1-.2f,.30f,z+.03f},.05f,.03f,{0xb9a058,.5f,.2f,0,Surface::Paint}); // A ladder on top.
        }
        if (b.end==Tail::Box) {
            const float x0=-c.length+.012f,x1=b.rearScreen.x-.10f,z0=.76f,z1=c.roof-.015f,y=c.width-.008f;
            const Mat edge=steel(0xa9afb2,.35f);
            g.quad({x1,y,z0},{x0,y,z0},{x0,y,z1},{x1,y,z1},Panel);
            g.quad({x0,0,z1},{x1,0,z1},{x1,y,z1},{x0,y,z1},Panel);
            g.quad({x1,0,z0},{x1,y,z0},{x1,y,z1},{x1,0,z1},Panel);
            g.quad({x0,y,z0},{x0,0,z0},{x0,0,z1},{x0,y,z1},Panel);
            g.quad({x0,0,z0},{x0,y,z0},{x1,y,z0},{x1,0,z0},Hollow);
            if (detail<2) {
                const float t=.03f;
                for (float z:{z0+t,z1-t}) {
                    g.box({.5f*(x0+x1),y,z},{x1-x0,.012f,2*t},edge);
                    g.box({x0,.5f*y,z},{.012f,y,2*t},edge);
                }
                for (float x:{x0+t,x1-t}) g.box({x,y,.5f*(z0+z1)},{2*t,.012f,z1-z0},edge);
                g.box({x0,y-t,.5f*(z0+z1)},{.012f,2*t,z1-z0},edge);
                g.box({x0-.002f,.010f,.5f*(z0+z1)},{.008f,.020f,z1-z0-.10f},Gap);
                g.box({x0-.012f,.10f,.5f*(z0+z1)},{.024f,.028f,z1-z0-.06f},edge);
                for (float z:{1.05f,1.40f,1.75f}) g.box({x0-.008f,y-.10f,z},{.018f,.15f,.05f},edge);
            }
        }
        if (b.end==Tail::Doors && detail<2) {
            const auto split=[&](V3 a,V3 d) {g.quad(a-V3{.004f,0,0},V3{a.x-.004f,.007f,a.z},V3{d.x-.004f,.007f,d.z},d-V3{.004f,0,0},Gap);};
            const float s=hull.end;
            constexpr int parts=6; // The doors are curved.
            for (int i=0;i<parts;++i) {
                const float u=float(i)/parts,v=float(i+1)/parts,low=hull.seam(s,Bumper),high=hull.top(s);
                split(hull.wall(s,lerp(low,high,u)),hull.wall(s,lerp(low,high,v)));
                split(hull.cabin(Pi,u),hull.cabin(Pi,v));
            }
            const float share=.79f/b.house.x, corner=Pi-std::atan2(share,Hull::other(share,b.round));
            for (float u:{.14f,.78f}) g.box(hull.cabin(corner,u)-V3{.006f,0,0},{.03f,.05f,.10f},Plastic);
            g.box(hull.wall(hull.across(.62f,true),b.tail[4]-.05f)-V3{.006f,0,0},{.03f,.05f,.08f},Plastic);
        }
        // An exhaust for the older ones.
        if (!detail && b.face!=Nose::Plain && b.end!=Tail::Box) {
            const V3 p{hull.wall(hull.across(.52f,true),b.tail[0]+.02f).x,.52f,b.tail[0]+.005f};
            g.tube(p+V3{.16f,0,0},p-V3{.0f,0,0},.030f,steel(0x8b8f91,.35f),10,false);
        }
    }
    V3 onScreen(float y,float u,bool rear=false) const {
        const float share=y/b.house.x, a=std::atan2(std::abs(share),Hull::other(std::abs(share),b.round));
        V3 p=hull.cabin(rear ? Pi-a : a,u);
        if (y<0) p.y=-p.y;
        return p+V3{rear ? -.012f : .012f,0,.010f};
    }
    void badges(Geo whole) const {
        const auto ring=[&](V3 p) {
            whole.torus(p,{1,0,0},.036f,.0065f,Bright,detail ? 10 : 16,detail ? 3 : 5);
            whole.box(p,{.008f,.066f,.010f},Bright);
        };
        const float nose=lerp(hull.seam(0,LampLow),hull.seam(0,LampHigh),b.face==Nose::Plain ? 1.f : .5f);
        ring(hull.wall(0,nose)+V3{.004f,0,0});
        if (b.end==Tail::Box || b.end==Tail::Doors) return;
        // Between the plate and the edge of the lid, or below a plate that hangs high.
        const float from=hull.seam(hull.end,Bumper), to=hull.top(hull.end)-Edge;
        const float z=to-b.plate-.07f>.09f ? .5f*(to+b.plate+.07f) : .5f*(from+b.plate-.07f);
        if (std::abs(z-b.plate)>.11f && b.back!=Optic::Bar) ring(hull.wall(hull.end,z)-V3{.004f,0,0});
        const float lamp=hull.seam(hull.end,LampLow), y=std::max(.60f*b.stop.x+.06f,.26f+.016f*float(b.name.size())); // Clear of the plate and of a bumper that stands out.
        const float low=b.bumper!=Bumper::Paint ? lamp+.03f : b.plate>from ? from+.045f : lamp-.05f;
        whole.text({hull.wall(hull.across(y,true),low).x-.004f,y,low},{0,1,0},Up,b.name,.052f,Mat{0xd3d7d9,.24f,.7f});
    }
    V3 wheel() const {
        const V3 place=seat();
        return {place.x+.44f,-place.y,std::min(headrest(place.x)-.36f,place.z+.40f)};
    }
    // Hands on the wheel, seat on the left.
    Mesh driver(int look) const {
        constexpr RGB skin[]{0xd9a684,0x8a5a3c,0xc48a63,0x5b3a28}, hair[]{0x2a1c14,0x14100e,0x6e4a2a,0x1b1615}, shirt[]{0x5d6b78,0xa8442f,0xd9d6cc,0x2c3f35};
        Mesh mesh;
        Geo whole{mesh};
        const V3 place=seat(), hub=wheel();
        const float top=headrest(place.x)+.05f, x=place.x+.05f, y=-place.y;
        const Mat cloth{shirt[look],.9f}, face{skin[look],.62f}, locks{hair[look],.85f};
        const int sides=detail ? 8 : 12, rings=detail ? 5 : 8;
        whole.ellipsoid({x-.02f,y,top-.125f},{.086f,.071f,.112f},face,sides,rings);
        whole.ellipsoid({x-.050f,y,top-.068f},{.098f,.084f,.082f},locks,sides,rings);
        whole.box({x+.058f,y,top-.118f},{.016f,.112f,.026f},Black); // Dark glasses.
        whole.cone({x-.05f,y,top-.34f},{x-.045f,y,top-.18f},.060f,.052f,face,8,false);
        whole.ellipsoid({x-.04f,y,top-.56f},{.125f,.205f,.27f},cloth,sides,rings);
        for (float side:{-1.f,1.f}) {
            const V3 shoulder{x-.02f,y+side*.19f,top-.38f}, elbow{x+.20f,y+side*.25f,top-.60f}, hand=hub+V3{-.03f,side*.17f,.05f};
            whole.cone(shoulder,elbow,.056f,.045f,cloth,7);
            whole.cone(elbow,hand,.045f,.032f,cloth,7);
            whole.ellipsoid(hand,{.045f,.035f,.045f},face,7,5);
        }
        return mesh;
    }
    // What the two sides do not share.
    void middle(Geo whole) const {
        if (!detail) for (float y:{-.52f,.06f}) {
            whole.beam(onScreen(y,.02f),onScreen(y+.50f,.10f),.018f,.012f,Plastic);
        }
        if (detail<2) {
            badges(whole);
            if (b.end==Tail::Hatch && b.back!=Optic::Bar) whole.beam(onScreen(.02f,.05f,true),onScreen(-.34f,.20f,true),.020f,.014f,Plastic);
            if (b.rim!=Rim::Steel && b.extra==Extra::None) {
                // The antenna.
                const float x=b.rearScreen.y+.16f, z=hull.ceilingHeight({x,0})-.001f;
                const V3 tip{x-.045f,0,z+.056f}, nose{x+.10f,0,z+.004f};
                const Mat& m=b.twoTone ? Black : Coat;
                for (float side:{-1.f,1.f}) {
                    const V3 foot{x-.060f,side*.017f,z};
                    plate(whole,nose,foot,tip,tip,{x,9*side,z},m);
                    if (side>0) plate(whole,foot,{foot.x,-foot.y,z},tip,tip,{x-9,0,z},m);
                }
            }
        }
        if (!detail) {
            const V3 place=seat(), hub=wheel();
            Geo column=whole.local(hub,0,-.42f);
            column.torus({},{1,0,0},.182f,.014f,Dash,18,5);
            for (float turn:{.2f,Pi-.2f,1.5f*Pi}) column.beam({},{0,.178f*std::cos(turn),.178f*std::sin(turn)},.03f,.016f,Dash);
            const V3 glass=hull.cabin(0,.86f)-V3{.10f,0,.0f};
            whole.box(glass,{.02f,.24f,.062f},Dash);
            whole.box({hub.x+.10f,.02f,place.z+.42f},{.012f,.30f,.17f},Mat{0x1a2c36,.10f,.2f,.10f}); // The screen in the middle.
        }
        if (b.extra==Extra::Livery || b.end==Tail::Box) for (float side:{-1.f,1.f}) {
            const bool box=b.end==Tail::Box;
            const float x=box ? -.98f : -.84f, z=box ? 1.42f : 1.50f;
            const float y=box ? c.width-.004f : hull.cabin(hull.angleAt(x),.5f).y+.010f;
            const float lean=box ? 0.f : (hull.cabin(hull.angleAt(x),.85f).y-hull.cabin(hull.angleAt(x),.15f).y)/(hull.cabin(hull.angleAt(x),.85f).z-hull.cabin(hull.angleAt(x),.15f).z);
            livery(whole,side,{x,side*y,z},unit(V3{0,side*lean,1}),box);
        }
        if (b.extra==Extra::Cab) cab(whole);
        if (b.extra==Extra::Shuttle) {
            const V3 p=hull.cabin(0,.92f);
            whole.box({p.x+.02f,0,p.z},{.05f,1.06f,.17f},Black);
            whole.text({p.x+.049f,0,p.z},{0,-1,0},Up,"HELIX LOOP",.13f,lit(0xffb347,1.6f));
        }
    }
    void cab(Geo whole) const {
        const float x=.02f,z=hull.ceilingHeight({x,0});
        const auto at=[&](float front,float y,float up) {return V3{x+front*(.085f-.030f*up),y*(.31f-.05f*up),z-.012f+.165f*up};};
        for (float end:{-1.f,1.f}) {
            plate(whole,at(end,-1,.12f),at(end,1,.12f),at(end,1,.92f),at(end,-1,.92f),{9*end,0,z},lit(0xffcb62,1.6f));
            if (detail>=2) continue;
            const V3 up=unit(at(end,0,1)-at(end,0,0)), read{0,-end,0};
            whole.text(at(end,0,.52f)+cross(up,read)*.005f,read,up,"TAXI",.105f,Mat{0x161d24,.41f,.2f});
        }
        for (float y:{-1.f,1.f}) plate(whole,at(-1,y,.12f),at(1,y,.12f),at(1,y,.92f),at(-1,y,.92f),{0,9*y,z},Plastic);
        for (V2 band:{V2{-.05f,.12f},V2{.92f,1.f}}) for (float y:{-1.f,1.f}) {
            plate(whole,at(-1,y,band.x),at(1,y,band.x),at(1,y,band.y),at(-1,y,band.y),{0,9*y,z},Plastic);
            plate(whole,at(y,-1,band.x),at(y,1,band.x),at(y,1,band.y),at(y,-1,band.y),{9*y,0,z},Plastic);
        }
        plate(whole,at(-1,-1,1),at(1,-1,1),at(1,1,1),at(-1,1,1),{0,0,9},Plastic);
        if (detail>=2) return;
        constexpr Mat ink{0x161d24,.41f,.1f};
        const bool old=b.bumper==Bumper::Chrome;
        const float height=old ? .55f : b.waist-.02f, y=hull.wall(hull.at(0),b.waist).y+.004f;
        for (float side:{-1.f,1.f}) whole.text({b.posts[1]+(old ? .36f : 0.f),side*y,height},{side,0,0},Up,"RAIN TAXI",old ? .13f : .215f,ink,.64f);
    }
    void checkers() { // Along the doors of the old cab.
        if (b.extra!=Extra::Cab || b.bumper!=Bumper::Chrome || detail>=2) return;
        constexpr Mat ink{0x161d24,.41f,.1f};
        const float from=hull.at(foreDoor())+.05f, to=hull.at(aftDoor())-.05f, size=.062f;
        for (int i=0;from+float(i+1)*size<to;++i) {
            const float s=from+float(i)*size, low=b.waist+(i%2 ? .115f+.5f*size : .115f);
            patch(s,s+size,low,low+.5f*size,.0025f,ink);
        }
    }
    static void livery(Geo whole,float side,V3 center,V3 up,bool box) {
        const V3 read{side,0,0}, out=cross(up,read);
        const auto at=[&](float x,float z,float lift=0) {return center+read*x+up*z+out*lift;};
        if (box) {
            constexpr Mat sea{0x1c5c74,.38f};
            whole.quad(at(-1.25f,-.34f),at(1.25f,-.34f),at(1.25f,-.50f),at(-1.25f,-.50f),sea);
            whole.text(at(0,.10f,.004f),read,up,"FATHOMFOLD",.40f,sea,.56f);
            whole.text(at(.33f,-.20f,.004f),read,up,"CARGO",.20f,sea);
            return;
        }
        constexpr Mat marine{0x112b38,.39f}, ice{0xa3e4ea,.36f}, chalk{0xf0f5ed,.45f};
        whole.quad(at(-1.16f,.21f),at(.64f,.21f),at(.56f,-.21f),at(-1.16f,-.21f),marine);
        whole.quad(at(.64f,.21f),at(1.16f,.21f),at(1.16f,-.21f),at(.56f,-.21f),ice);
        whole.quad(at(-1.09f,.14f,.004f),at(-.89f,.14f,.004f),at(-.81f,.06f,.004f),at(-1.09f,.06f,.004f),chalk);
        whole.quad(at(-1.09f,.06f,.004f),at(-.81f,.06f,.004f),at(-.81f,-.14f,.004f),at(-1.09f,-.14f,.004f),chalk);
        whole.text(at(-.10f,0,.004f),read,up,"RIMEHOOK",.277f,chalk);
        whole.text(at(.882f,0,.004f),read,up,"ICE",.277f,marine,.54f);
    }
    void plates(Geo whole) const {
        constexpr Mat enamel{0xd8d7c7,.24f,0,.06f}, sheet{0xd8d7c7,.24f};
        for (int i=0;i<2;++i) {
            const auto [x,y,z]=plateAt(hull,i);
            const float s=i ? -1.f : 1.f;
            whole.box({x-s*.006f,0,z},{.016f,.47f,.135f},Plastic);
            plate(whole,{x+s*.003f,-.218f,z-.057f},{x+s*.003f,.218f,z-.057f},{x+s*.003f,.218f,z+.057f},{x+s*.003f,-.218f,z+.057f},{9*s,0,z},i ? enamel : sheet);
        }
    }
};

// Rings of one profile around the axle, from outside to inside. The axle is Y, outboard is positive.
void lathe(Geo g,std::span<const V2> profile,int sides,Mat m,float crease=0) {
    std::vector<std::uint32_t> last;
    for (std::size_t i=0;i+1<profile.size();++i) {
        const V2 a=profile[i],b=profile[i+1], n=unit(V2{a.y-b.y,b.x-a.x}); // Radius and offset.
        const auto normal=[&](std::size_t k) {
            if (crease>0) return n;
            const V2 before=k ? unit(V2{profile[k-1].y-profile[k].y,profile[k].x-profile[k-1].x}) : n;
            const V2 after=k+1<profile.size() ? unit(V2{profile[k].y-profile[k+1].y,profile[k+1].x-profile[k].x}) : n;
            return unit(before+after,n);
        };
        const V2 na=normal(i),nb=normal(i+1);
        std::uint32_t old[2]{};
        for (int k=0;k<=sides;++k) {
            const V2 d=dir(Tau*float(k%sides)/float(sides));
            const auto p=g.vertex({d.x*a.x,a.y,d.y*a.x},{d.x*na.x,na.y,d.y*na.x},{float(k)/float(sides),0},m);
            const auto q=g.vertex({d.x*b.x,b.y,d.y*b.x},{d.x*nb.x,nb.y,d.y*nb.x},{float(k)/float(sides),1},m);
            if (k) {g.face(old[0],p,q); g.face(old[0],q,old[1]);}
            old[0]=p; old[1]=q;
        }
    }
}

// A tire on its rim. Outboard is +Y, the middle of the tread lies at the origin.
Mesh rolling(const StreetBody& b,int detail,bool failed) {
    Mesh mesh;
    Geo g{mesh};
    const auto& c=streetChassis[b.style];
    const float r=c.radius, rim=r*(b.rim==Rim::Steel ? .64f : b.style==1 ? .62f : .695f), wide=.094f;
    const int sides=detail==0 ? 30 : detail==1 ? 16 : detail==2 ? 10 : 8;
    constexpr Mat tread=rubber(0x17181a), wall=rubber(0x202124), dark{0x0b0c0d,.7f,.3f};
    if (failed) {
        // A strip of the belt still runs under the rim. Torn flaps show the cord.
        const float belt=failedRadius(TrafficCar{.style=b.style}.chassis(),true);
        const V2 shoe[]{{belt,.030f},{belt,-wide+.010f},{rim,-wide+.01f}};
        lathe(g,shoe,sides,wall,1);
        for (int layer=0;layer<2;++layer) {
            Rng rng{unsigned(b.style*2+layer)};
            const Mat m=layer ? wall : rubber(0x827764);
            const float y=layer ? wide-.006f : wide-.016f;
            for (int i=0;i<sides;++i) {
                const V2 d=dir(Tau*float(i)/float(sides)),e=dir(Tau*float(i+1)/float(sides));
                const float a=lerp(rim,r,rng.range(.10f,layer ? .60f : .85f)),c0=lerp(rim,r,rng.range(.05f,layer ? .45f : .70f));
                plate(g,{d.x*rim,y,d.y*rim},{e.x*rim,y,e.y*rim},{e.x*c0,y+.006f,e.y*c0},{d.x*a,y+.010f,d.y*a},{0,9,0},m);
            }
        }
    } else if (detail<2) {
        const V2 outer[]{{rim,wide-.022f},{lerp(rim,r,.30f),wide+.002f},{lerp(rim,r,.72f),wide+.001f},{r-.012f,wide-.012f},{r,wide-.030f}};
        const V2 shoe[]{{r,wide-.030f},{r,-wide+.030f}};
        const V2 inner[]{{r,-wide+.030f},{r-.02f,-wide},{rim,-wide+.01f}};
        lathe(g,outer,sides,wall);
        lathe(g,shoe,sides,tread);
        lathe(g,inner,sides,wall);
    } else {
        const V2 simple[]{{rim,wide},{r-.01f,wide},{r,-wide}};
        lathe(g,simple,sides,wall,1);
    }
    const Mat alloy=steel(b.rim==Rim::Vane ? 0x8b949b : b.rim==Rim::Twin ? 0x3b4046 : 0xb4babd,.30f), hollow=dark;
    const float lip=wide-.020f;
    if (detail>=2) {
        const V2 disc[]{{.001f,lip-.012f},{rim,lip}};
        lathe(g,disc,sides,b.rim==Rim::Twin ? alloy : Mat{0x6e757b,.4f,.6f});
        return mesh;
    }
    const V2 flange[]{{rim-.022f,lip-.004f},{rim-.012f,lip+.004f},{rim+.002f,lip}};
    const V2 barrel[]{{rim-.03f,-.03f},{rim-.022f,lip-.004f}};
    lathe(g,flange,sides,alloy);
    lathe(g,barrel,sides,hollow);
    // The brake behind the spokes, and the dark behind that.
    const V2 back[]{{.001f,-.031f},{rim-.03f,-.03f}}, brake[]{{.001f,.012f},{.60f*rim,.012f}};
    lathe(g,back,sides,dark);
    if (!detail) lathe(g,brake,20,steel(0x7d7a76,.42f));
    const float hub=.17f*rim, outer=rim-.018f;
    const auto spoke=[&](float angle,float slant,float root,float tip,float high,Mat m) {
        const V2 d=dir(angle),e=dir(angle+slant);
        const auto at=[&](V2 along,float radius,float side,float y) {return V3{along.x*radius-along.y*side,y,along.y*radius+along.x*side};};
        const V3 a=at(d,hub*.7f,-root,lip-.020f),b1=at(d,hub*.7f,root,lip-.020f),p=at(e,outer,-tip,lip-.004f),q=at(e,outer,tip,lip-.004f);
        const V3 m0=(a+b1)*.5f+V3{0,high,0},m1=(p+q)*.5f+V3{0,high*.6f,0}, drop{0,-.034f,0};
        const V3 toward{0,9,0};
        plate(g,a,p,m1,m0,toward,m);
        plate(g,m0,m1,q,b1,toward,m);
        if (detail) return;
        plate(g,a,p,p+drop,a+drop,a+at(d,0,-1,0),m);
        plate(g,b1,q,q+drop,b1+drop,b1+at(d,0,1,0),m);
    };
    switch (b.rim) {
    case Rim::Five: for (int i=0;i<5;++i) spoke(Tau*(float(i)+.25f)/5,0,.030f,.026f,.007f,alloy); break;
    case Rim::Twin: for (int i=0;i<5;++i) for (float s:{-.17f,.17f}) spoke(Tau*(float(i)+.25f)/5+s,s*.25f,.012f,.011f,.004f,alloy); break;
    case Rim::Vane: for (int i=0;i<9;++i) spoke(Tau*float(i)/9,.26f,.014f,.024f,.006f,alloy); break;
    case Rim::Disc:
    case Rim::Steel: {
        // A full cover, or a pressed steel wheel, with holes toward the edge.
        const bool plain=b.rim==Rim::Steel;
        const Mat m=plain ? steel(0x8a8f92,.46f) : Mat{0xb9c0c4,.30f,.45f};
        const V2 dish[]{{.30f*rim,lip-(plain ? .030f : .002f)},{.62f*rim,lip-(plain ? .006f : .001f)}}, ring[]{{.84f*rim,lip-.006f},{rim-.018f,lip-.002f}};
        lathe(g,dish,sides,m);
        lathe(g,ring,sides,m);
        const int holes=plain ? 8 : 5;
        for (int i=0;i<holes;++i) spoke(Tau*(float(i)+.25f)/float(holes),plain ? 0 : .30f,plain ? .02f : .03f,plain ? .055f : .075f,0,m);
        break;
    }
    }
    const V2 cap[]{{.001f,lip+.001f},{hub*.8f,lip-.002f},{hub,lip-.022f}};
    lathe(g,cap,detail ? 8 : 14,b.rim==Rim::Steel ? steel(0x4a4f53,.5f) : alloy);
    return mesh;
}
} // namespace

std::span<const StreetBody> streetBodies() {
    static constexpr StreetBody bodies[]{
        { // Hatchback.
            .style=0,.square=4.6f,
            .front={{{.18f,.15f},{.27f,.045f},{.38f,.006f},{.50f,.0f},{.62f,.030f},{.74f,.105f}}},
            .rear={{{.20f,.16f},{.30f,.05f},{.40f,.006f},{.54f,.0f},{.66f,.045f},{.94f,.12f}}},
            .rail={{{-1.95f,.93f},{-1.2f,.955f},{.2f,.925f},{1.0f,.895f},{1.92f,.735f}}},
            .hood={{{.9f,1.0f},{1.3f,.965f},{1.7f,.87f},{1.93f,.75f}}},
            .deck={{{-1.93f,.94f},{-1.8f,.98f},{-1.5f,1.0f}}},
            .sill=.21f,.tuck=.055f,.waist=.62f,
            .nose={.20f,.27f,.40f,.52f,.595f,.70f},.flank={.215f,.30f,.42f,.52f,.66f,.70f},.tail={.25f,.34f,.46f,.58f,.70f,.89f},
            .middle=-.17f,.screen={1.17f,.34f},.rearScreen={-1.88f,-1.56f},.house={.805f,.625f},
            .roof={{{-1.6f,1.44f},{-.35f,1.50f},{.4f,1.445f}}},.crown=.045f,.round=4.2f,
            .posts={-1.46f,-.17f,.80f,0},
            .lamp={.50f,1.80f},.stop={.52f,-1.80f},.head=Optic::Slim,.back=Optic::Stack,.face=Nose::Grille,
            .openings={.49f,.60f},.rim=Rim::Five,.end=Tail::Hatch,.bumper=Bumper::Paint,.extra=Extra::None,
            .clad=false,.twoTone=false,.plate=.64f,.name="MOTE"
        },
        { // Crossover.
            .style=0,.square=5.2f,
            .front={{{.22f,.14f},{.32f,.040f},{.44f,.0f},{.58f,.006f},{.76f,.022f},{.88f,.075f}}},
            .rear={{{.24f,.15f},{.34f,.045f},{.46f,.0f},{.60f,.006f},{.76f,.045f},{1.0f,.13f}}},
            .rail={{{-1.95f,.99f},{-1.2f,1.005f},{.2f,.975f},{1.0f,.95f},{1.94f,.865f}}},
            .hood={{{.9f,1.06f},{1.3f,1.03f},{1.7f,.96f},{1.94f,.875f}}},
            .deck={{{-1.93f,1.0f},{-1.8f,1.04f},{-1.5f,1.05f}}},
            .sill=.26f,.tuck=.045f,.waist=.70f,
            .nose={.24f,.32f,.46f,.56f,.66f,.82f},.flank={.265f,.38f,.50f,.58f,.74f,.78f},.tail={.28f,.38f,.50f,.64f,.72f,.95f},
            .middle=-.17f,.screen={1.10f,.36f},.rearScreen={-1.86f,-1.52f},.house={.81f,.635f},
            .roof={{{-1.6f,1.40f},{-.35f,1.455f},{.4f,1.41f}}},.crown=.035f,.round=4.6f,
            .posts={-1.40f,-.17f,.78f,0},
            .lamp={.55f,1.84f},.stop={.60f,-1.78f},.head=Optic::Square,.back=Optic::Slim,.face=Nose::Bars,
            .openings={.50f,.62f},.rim=Rim::Twin,.end=Tail::Hatch,.bumper=Bumper::Plastic,.extra=Extra::Rails,
            .clad=true,.twoTone=false,.plate=.60f,.name="TARN X"
        },
        { // Pod.
            .style=0,.square=3.6f,
            .front={{{.18f,.13f},{.28f,.030f},{.42f,.0f},{.58f,.010f},{.74f,.050f},{.92f,.145f}}},
            .rear={{{.20f,.14f},{.30f,.035f},{.44f,.0f},{.60f,.010f},{.78f,.050f},{1.0f,.130f}}},
            .rail={{{-1.95f,.97f},{-1.2f,.95f},{.2f,.915f},{1.0f,.90f},{1.92f,.865f}}},
            .hood={{{1.2f,1.02f},{1.5f,.99f},{1.75f,.935f},{1.93f,.875f}}},
            .deck={{{-1.93f,.98f},{-1.8f,1.02f},{-1.5f,1.03f}}},
            .sill=.20f,.tuck=.050f,.waist=.58f,
            .nose={.20f,.28f,.38f,.52f,.66f,.72f},.flank={.21f,.30f,.42f,.52f,.62f,.66f},.tail={.22f,.32f,.44f,.62f,.80f,.86f},
            .middle=-.10f,.screen={1.58f,.60f},.rearScreen={-1.88f,-1.46f},.house={.80f,.62f},
            .roof={{{-1.5f,1.41f},{-.25f,1.50f},{.65f,1.42f}}},.crown=.05f,.round=3.8f,
            .posts={-1.42f,-.24f,1.08f,0},
            .lamp={.44f,1.86f},.stop={.44f,-1.86f},.head=Optic::Bar,.back=Optic::Bar,.face=Nose::Plain,
            .openings={0,.46f},.rim=Rim::Disc,.end=Tail::Hatch,.bumper=Bumper::Paint,.extra=Extra::None,
            .clad=false,.twoTone=true,.plate=.52f,.name="PEBBLE"
        },
        { // An old hatchback, square and upright.
            .style=0,.square=7.5f,
            .front={{{.20f,.12f},{.30f,.045f},{.38f,.0f},{.52f,.0f},{.55f,.065f},{.84f,.10f}}},
            .rear={{{.22f,.12f},{.32f,.045f},{.38f,.0f},{.53f,.0f},{.56f,.065f},{.94f,.10f}}},
            .rail={{{-1.95f,.915f},{-1.2f,.915f},{.2f,.905f},{1.0f,.90f},{1.95f,.835f}}},
            .hood={{{.9f,.975f},{1.3f,.955f},{1.7f,.91f},{1.95f,.845f}}},
            .deck={{{-1.93f,.925f},{-1.8f,.95f},{-1.5f,.96f}}},
            .sill=.22f,.tuck=.035f,.waist=.70f,
            .nose={.21f,.28f,.38f,.53f,.60f,.80f},.flank={.22f,.29f,.40f,.53f,.70f,.74f},.tail={.23f,.31f,.38f,.54f,.62f,.80f},
            .middle=-.20f,.screen={.95f,.46f},.rearScreen={-1.86f,-1.50f},.house={.80f,.655f},
            .roof={{{-1.6f,1.46f},{-.35f,1.50f},{.5f,1.465f}}},.crown=.030f,.round=6.0f,
            .posts={-1.30f,-.22f,.72f,0},
            .lamp={.46f,1.93f},.stop={.55f,-1.90f},.head=Optic::Round,.back=Optic::Square,.face=Nose::Grille,
            .openings={.45f,0},.rim=Rim::Steel,.end=Tail::Hatch,.bumper=Bumper::Plastic,.extra=Extra::None,
            .clad=false,.twoTone=false,.plate=.72f,.name="VOLE 4"
        },
        { // Panel van.
            .style=1,.square=6.0f,
            .front={{{.22f,.14f},{.32f,.040f},{.44f,.0f},{.60f,.004f},{.86f,.050f},{1.04f,.13f}}},
            .rear={{{.26f,.10f},{.34f,.020f},{.42f,.0f},{.58f,.0f},{.62f,.045f},{1.12f,.050f}}},
            .rail={{{-2.3f,1.10f},{-1.2f,1.10f},{.4f,1.08f},{1.4f,1.06f},{2.28f,1.0f}}},
            .hood={{{1.3f,1.28f},{1.7f,1.22f},{2.05f,1.12f},{2.28f,1.01f}}},
            .deck={{{-2.3f,1.11f},{-2.2f,1.11f},{-1.8f,1.11f}}},
            .sill=.26f,.tuck=.040f,.waist=.74f,
            .nose={.25f,.34f,.52f,.62f,.70f,.92f},.flank={.27f,.38f,.52f,.62f,.80f,.84f},.tail={.32f,.40f,.44f,.58f,.70f,1.05f},
            .middle=-.05f,.screen={1.90f,1.16f},.rearScreen={-2.335f,-2.27f},.house={.885f,.765f},
            .roof={{{-2.3f,2.00f},{-.2f,2.06f},{1.25f,1.98f}}},.crown=.045f,.round=8.0f,
            .posts={.46f,.36f,1.46f,0},
            .lamp={.56f,2.14f},.stop={.80f,-2.28f},.head=Optic::Square,.back=Optic::Stack,.face=Nose::Grille,
            .openings={.54f,.62f},.rim=Rim::Steel,.end=Tail::Doors,.bumper=Bumper::Plastic,.extra=Extra::Livery,
            .clad=false,.twoTone=false,.plate=.66f,.name="DRAY"
        },
        { // Pickup.
            .style=1,.square=6.0f,
            .front={{{.28f,.13f},{.38f,.040f},{.48f,.0f},{.66f,.0f},{.72f,.045f},{1.08f,.085f}}},
            .rear={{{.36f,.12f},{.44f,.030f},{.50f,.0f},{.64f,.0f},{.68f,.055f},{1.16f,.060f}}},
            .rail={{{-2.3f,1.12f},{-1.2f,1.12f},{.2f,1.09f},{1.2f,1.07f},{2.3f,1.02f}}},
            .hood={{{.9f,1.17f},{1.4f,1.15f},{1.95f,1.10f},{2.3f,1.03f}}},
            .deck={{{-2.3f,1.12f},{-1.6f,1.12f},{-.6f,1.12f}}},
            .sill=.34f,.tuck=.040f,.waist=.80f,
            .nose={.30f,.40f,.50f,.67f,.76f,.98f},.flank={.35f,.46f,.56f,.66f,.86f,.90f},.tail={.42f,.47f,.50f,.65f,.74f,1.06f},
            .middle=.28f,.screen={1.18f,.62f},.rearScreen={-.66f,-.56f},.house={.83f,.685f},
            .roof={{{-.6f,1.74f},{0.f,1.775f},{.7f,1.735f}}},.crown=.035f,.round=5.5f,
            .posts={-.50f,.22f,.98f,0},
            .lamp={.60f,2.20f},.stop={.76f,-2.24f},.head=Optic::Square,.back=Optic::Stack,.face=Nose::Bars,
            .openings={.57f,.50f},.rim=Rim::Five,.end=Tail::Bed,.bumper=Bumper::Chrome,.extra=Extra::Rack,
            .clad=true,.twoTone=false,.plate=.58f,.name="BALLAST"
        },
        { // Delivery truck with a box.
            .style=1,.square=7.5f,
            .front={{{.26f,.12f},{.36f,.030f},{.46f,.0f},{.64f,.0f},{.82f,.020f},{1.06f,.060f}}},
            .rear={{{.36f,.12f},{.42f,.040f},{.46f,.0f},{.60f,.0f},{.64f,.030f},{.76f,.040f}}},
            .rail={{{-2.3f,.76f},{.2f,.76f},{.62f,.98f},{1.4f,1.04f},{2.3f,1.05f}}},
            .hood={{{1.7f,1.22f},{1.95f,1.18f},{2.15f,1.12f},{2.3f,1.06f}}},
            .deck={{{-2.3f,.77f},{-.8f,.77f},{.5f,.80f}}},
            .sill=.34f,.tuck=.050f,.waist=.62f,
            .nose={.28f,.38f,.52f,.64f,.70f,.90f},.flank={.36f,.42f,.50f,.56f,.64f,.66f},.tail={.40f,.44f,.47f,.58f,.61f,.70f},
            .middle=1.15f,.screen={2.10f,1.62f},.rearScreen={.62f,.66f},.house={.885f,.765f},
            .roof={{{.7f,1.88f},{1.15f,1.90f},{1.65f,1.86f}}},.crown=.035f,.round=7.5f,
            .posts={.78f,.70f,1.76f,0},
            .lamp={.60f,2.24f},.stop={.56f,-2.30f},.head=Optic::Square,.back=Optic::Square,.face=Nose::Grille,
            .openings={.57f,.66f},.rim=Rim::Steel,.end=Tail::Box,.bumper=Bumper::Plastic,.extra=Extra::None,
            .clad=false,.twoTone=false,.plate=.53f,.name="CRATE"
        },
        { // Shuttle bus.
            .style=1,.square=5.0f,
            .front={{{.20f,.12f},{.30f,.030f},{.44f,.0f},{.64f,.006f},{.88f,.045f},{1.04f,.10f}}},
            .rear={{{.22f,.12f},{.32f,.030f},{.44f,.0f},{.64f,.0f},{.90f,.020f},{1.06f,.045f}}},
            .rail={{{-2.3f,1.02f},{-1.2f,1.02f},{.4f,1.00f},{1.4f,.99f},{2.28f,1.0f}}},
            .hood={{{1.5f,1.14f},{1.8f,1.12f},{2.08f,1.07f},{2.28f,1.01f}}},
            .deck={{{-2.3f,1.03f},{-2.2f,1.03f},{-1.8f,1.03f}}},
            .sill=.24f,.tuck=.030f,.waist=.66f,
            .nose={.24f,.32f,.48f,.62f,.74f,.84f},.flank={.25f,.34f,.48f,.60f,.72f,.76f},.tail={.25f,.34f,.48f,.62f,.74f,.94f},
            .middle=-.05f,.screen={2.06f,1.52f},.rearScreen={-2.32f,-2.20f},.house={.890f,.775f},
            .roof={{{-2.2f,2.00f},{-.2f,2.06f},{1.6f,2.00f}}},.crown=.045f,.round=6.5f,
            .posts={-2.06f,.52f,1.70f,-.80f},
            .lamp={.52f,2.16f},.stop={.70f,-2.20f},.head=Optic::Slim,.back=Optic::Round,.face=Nose::Plain,
            .openings={0,.60f},.rim=Rim::Disc,.end=Tail::Hatch,.bumper=Bumper::Paint,.extra=Extra::Shuttle,
            .clad=false,.twoTone=true,.plate=.56f,.name="LOOP 9"
        },
        { // Cab.
            .style=2,.square=4.8f,
            .front={{{.20f,.14f},{.30f,.035f},{.42f,.0f},{.56f,.004f},{.72f,.030f},{.88f,.095f}}},
            .rear={{{.22f,.14f},{.32f,.035f},{.44f,.0f},{.60f,.004f},{.76f,.035f},{1.02f,.10f}}},
            .rail={{{-1.95f,1.0f},{-1.2f,1.0f},{.2f,.97f},{1.0f,.94f},{1.93f,.865f}}},
            .hood={{{1.0f,1.05f},{1.35f,1.02f},{1.7f,.955f},{1.93f,.875f}}},
            .deck={{{-1.93f,1.01f},{-1.8f,1.04f},{-1.5f,1.05f}}},
            .sill=.23f,.tuck=.045f,.waist=.66f,
            .nose={.22f,.30f,.42f,.55f,.64f,.78f},.flank={.235f,.32f,.46f,.56f,.70f,.74f},.tail={.25f,.34f,.46f,.62f,.72f,.95f},
            .middle=-.18f,.screen={1.26f,.50f},.rearScreen={-1.89f,-1.66f},.house={.81f,.655f},
            .roof={{{-1.7f,1.56f},{-.4f,1.62f},{.55f,1.565f}}},.crown=.045f,.round=4.8f,
            .posts={-1.56f,-.18f,.90f,-1.10f},
            .lamp={.52f,1.82f},.stop={.62f,-1.82f},.head=Optic::Slim,.back=Optic::Stack,.face=Nose::Grille,
            .openings={.48f,.58f},.rim=Rim::Disc,.end=Tail::Hatch,.bumper=Bumper::Paint,.extra=Extra::Cab,
            .clad=false,.twoTone=false,.plate=.68f,.name="HACK 7"
        },
        { // An old cab.
            .style=2,.square=5.4f,
            .front={{{.22f,.13f},{.30f,.080f},{.38f,.0f},{.52f,.0f},{.56f,.080f},{.92f,.12f}}},
            .rear={{{.24f,.13f},{.32f,.080f},{.38f,.0f},{.52f,.0f},{.56f,.075f},{.96f,.12f}}},
            .rail={{{-1.95f,.92f},{-1.2f,.985f},{.2f,.98f},{1.0f,.96f},{1.93f,.90f}}},
            .hood={{{.8f,1.07f},{1.2f,1.055f},{1.65f,1.01f},{1.93f,.92f}}},
            .deck={{{-1.93f,.95f},{-1.75f,1.0f},{-1.4f,1.05f}}},
            .sill=.24f,.tuck=.030f,.waist=.72f,
            .nose={.23f,.30f,.38f,.52f,.62f,.84f},.flank={.24f,.31f,.42f,.54f,.76f,.80f},.tail={.25f,.32f,.38f,.52f,.64f,.82f},
            .middle=-.25f,.screen={.92f,.52f},.rearScreen={-1.76f,-1.42f},.house={.80f,.665f},
            .roof={{{-1.45f,1.53f},{-.45f,1.62f},{.55f,1.575f}}},.crown=.060f,.round=4.6f,
            .posts={-1.22f,-.22f,.70f,0},
            .lamp={.52f,1.88f},.stop={.62f,-1.86f},.head=Optic::Round,.back=Optic::Round,.face=Nose::Bars,
            .openings={.40f,0},.rim=Rim::Steel,.end=Tail::Boot,.bumper=Bumper::Chrome,.extra=Extra::Cab,
            .clad=false,.twoTone=false,.plate=.66f,.name="HACK"
        },
        { // Sedan.
            .style=3,.square=4.4f,
            .front={{{.17f,.15f},{.26f,.040f},{.37f,.004f},{.48f,.0f},{.60f,.030f},{.71f,.110f}}},
            .rear={{{.20f,.16f},{.30f,.045f},{.42f,.004f},{.55f,.0f},{.70f,.030f},{.90f,.090f}}},
            .rail={{{-1.93f,.885f},{-1.2f,.915f},{.1f,.88f},{.95f,.845f},{1.91f,.705f}}},
            .hood={{{.8f,.945f},{1.25f,.91f},{1.65f,.825f},{1.92f,.715f}}},
            .deck={{{-1.94f,.905f},{-1.65f,.955f},{-1.1f,.985f}}},
            .sill=.20f,.tuck=.055f,.waist=.60f,
            .nose={.19f,.26f,.38f,.50f,.56f,.665f},.flank={.205f,.29f,.40f,.50f,.64f,.68f},.tail={.23f,.32f,.44f,.56f,.68f,.84f},
            .middle=-.18f,.screen={1.12f,.28f},.rearScreen={-1.42f,-.84f},.house={.80f,.600f},
            .roof={{{-.9f,1.34f},{-.25f,1.41f},{.34f,1.36f}}},.crown=.045f,.round=4.0f,
            .posts={-1.03f,-.20f,.78f,0},
            .lamp={.50f,1.76f},.stop={.46f,-1.76f},.head=Optic::Slim,.back=Optic::Slim,.face=Nose::Grille,
            .openings={.49f,.62f},.rim=Rim::Five,.end=Tail::Boot,.bumper=Bumper::Paint,.extra=Extra::None,
            .clad=false,.twoTone=false,.plate=.62f,.name="SOLACE"
        },
        { // An old sedan with chrome.
            .style=3,.square=8.0f,
            .front={{{.20f,.10f},{.30f,.080f},{.37f,.0f},{.50f,.0f},{.54f,.080f},{.80f,.085f}}},
            .rear={{{.22f,.10f},{.30f,.080f},{.37f,.0f},{.50f,.0f},{.54f,.080f},{.88f,.085f}}},
            .rail={{{-1.95f,.865f},{-1.2f,.875f},{.1f,.865f},{.95f,.855f},{1.96f,.80f}}},
            .hood={{{.8f,.92f},{1.25f,.90f},{1.65f,.865f},{1.96f,.81f}}},
            .deck={{{-1.96f,.875f},{-1.65f,.90f},{-1.1f,.915f}}},
            .sill=.21f,.tuck=.030f,.waist=.70f,
            .nose={.20f,.28f,.37f,.50f,.58f,.765f},.flank={.215f,.28f,.40f,.52f,.70f,.73f},.tail={.22f,.29f,.37f,.50f,.62f,.80f},
            .middle=-.22f,.screen={.80f,.36f},.rearScreen={-1.16f,-.86f},.house={.79f,.645f},
            .roof={{{-.9f,1.37f},{-.25f,1.41f},{.4f,1.375f}}},.crown=.028f,.round=6.5f,
            .posts={-.94f,-.22f,.62f,0},
            .lamp={.50f,1.95f},.stop={.44f,-1.93f},.head=Optic::Square,.back=Optic::Square,.face=Nose::Bars,
            .openings={.49f,0},.rim=Rim::Steel,.end=Tail::Boot,.bumper=Bumper::Chrome,.extra=Extra::None,
            .clad=false,.twoTone=false,.plate=.43f,.name="PARLOR"
        },
        { // Electric fastback.
            .style=3,.square=3.8f,
            .front={{{.16f,.14f},{.24f,.035f},{.36f,.0f},{.46f,.006f},{.56f,.045f},{.66f,.130f}}},
            .rear={{{.20f,.18f},{.30f,.060f},{.44f,.006f},{.60f,.0f},{.78f,.020f},{.93f,.055f}}},
            .rail={{{-1.95f,.905f},{-1.2f,.90f},{0.f,.845f},{.95f,.80f},{1.90f,.655f}}},
            .hood={{{.9f,.90f},{1.3f,.84f},{1.65f,.755f},{1.91f,.665f}}},
            .deck={{{-1.95f,.93f},{-1.8f,.955f},{-1.4f,.97f}}},
            .sill=.18f,.tuck=.060f,.waist=.56f,
            .nose={.17f,.24f,.35f,.47f,.525f,.60f},.flank={.185f,.27f,.38f,.48f,.60f,.64f},.tail={.22f,.32f,.46f,.62f,.765f,.83f},
            .middle=-.15f,.screen={1.30f,.20f},.rearScreen={-1.84f,-.62f},.house={.80f,.575f},
            .roof={{{-.7f,1.35f},{-.2f,1.41f},{.26f,1.375f}}},.crown=.045f,.round=3.6f,
            .posts={-1.36f,-.22f,.88f,0},
            .lamp={.48f,1.72f},.stop={.46f,-1.74f},.head=Optic::Slim,.back=Optic::Bar,.face=Nose::Plain,
            .openings={0,.56f},.rim=Rim::Vane,.end=Tail::Hatch,.bumper=Bumper::Paint,.extra=Extra::None,
            .clad=false,.twoTone=true,.plate=.55f,.name="GLIDE E"
        },
        { // Wagon.
            .style=3,.square=4.8f,
            .front={{{.17f,.14f},{.26f,.040f},{.37f,.004f},{.48f,.0f},{.60f,.022f},{.74f,.090f}}},
            .rear={{{.20f,.15f},{.30f,.045f},{.42f,.004f},{.55f,.0f},{.70f,.030f},{.92f,.090f}}},
            .rail={{{-1.95f,.905f},{-1.2f,.91f},{.1f,.885f},{.95f,.86f},{1.93f,.745f}}},
            .hood={{{.8f,.95f},{1.25f,.925f},{1.65f,.855f},{1.93f,.755f}}},
            .deck={{{-1.93f,.915f},{-1.8f,.94f},{-1.5f,.95f}}},
            .sill=.20f,.tuck=.050f,.waist=.62f,
            .nose={.19f,.26f,.38f,.50f,.565f,.695f},.flank={.205f,.29f,.40f,.50f,.65f,.69f},.tail={.23f,.32f,.44f,.56f,.66f,.86f},
            .middle=-.20f,.screen={1.06f,.30f},.rearScreen={-1.90f,-1.64f},.house={.80f,.615f},
            .roof={{{-1.7f,1.335f},{-.4f,1.375f},{.36f,1.335f}}},.crown=.035f,.round=4.6f,
            .posts={-1.66f,-.20f,.76f,-1.02f},
            .lamp={.52f,1.80f},.stop={.58f,-1.80f},.head=Optic::Stack,.back=Optic::Stack,.face=Nose::Grille,
            .openings={.51f,.60f},.rim=Rim::Twin,.end=Tail::Hatch,.bumper=Bumper::Paint,.extra=Extra::Rails,
            .clad=false,.twoTone=false,.plate=.60f,.name="DROVER"
        }
    };
    return bodies;
}

namespace {
Mesh assemble(const StreetBody& body,int detail,bool open,Mesh* lid) {
    Builder half(body,detail);
    Mesh cover;
    Geo above{cover};
    half.sides();
    half.openings();
    half.arches();
    half.floor();
    half.lids(open,lid ? &above : nullptr);
    half.cabin();
    half.interior();
    half.mirror();
    half.handles();
    half.seams();
    half.checkers();
    half.bowls();
    half.extras();
    Mesh out;
    mirrorBody({out},half.half);
    if (lid) mirrorBody({*lid},cover);
    half.plates({out});
    half.middle({out});
    // Road dust lies on the lower sides, thickest behind the wheels.
    const auto dusty=[&](Mesh& mesh) {
        const auto& c=half.c;
        for (auto& v:mesh.vertices) {
            if (v.mat.surface!=Surface::Paint) continue;
            const float behind=std::max(smooth(.75f,.35f,std::abs(v.p.x-c.axle+.55f)),smooth(.75f,.35f,std::abs(v.p.x+c.axle+.55f)));
            v.uv={1-sat(smooth(.70f,.18f,v.p.z)*(.30f+.30f*behind)),0};
        }
    };
    dusty(out);
    if (lid) dusty(*lid);
    return out;
}
constexpr std::size_t MostBodies=16;
}  // namespace

const Mesh& streetShell(int body,int detail,bool open) {
    static std::array<std::array<Mesh,5>,MostBodies> shells;
    static std::array<std::array<std::once_flag,5>,MostBodies> made;
    const std::size_t i=std::size_t(body),k=open ? 4 : std::size_t(detail);
    std::call_once(made[i][k],[&] {shells[i][k]=assemble(streetBodies()[i],open ? 0 : detail,open,nullptr);});
    return shells[i][k];
}
const Mesh& streetLid(int body) {
    static std::array<Mesh,MostBodies> lids;
    static std::array<std::once_flag,MostBodies> made;
    const std::size_t i=std::size_t(body);
    std::call_once(made[i],[&] {assemble(streetBodies()[i],0,true,&lids[i]);});
    return lids[i];
}
const Mesh& streetDriver(int body,int look) {
    static std::array<std::array<Mesh,4>,MostBodies> drivers;
    static std::array<std::array<std::once_flag,4>,MostBodies> made;
    const std::size_t i=std::size_t(body),k=std::size_t(look);
    std::call_once(made[i][k],[&] {drivers[i][k]=Builder(streetBodies()[i],0).driver(look);});
    return drivers[i][k];
}
const Mesh& streetWheel(int body,int detail,bool failed) {
    static std::array<std::array<Mesh,5>,MostBodies> wheels;
    static std::array<std::array<std::once_flag,5>,MostBodies> made;
    const std::size_t i=std::size_t(body),k=failed ? 4 : std::size_t(detail);
    std::call_once(made[i][k],[&] {wheels[i][k]=rolling(streetBodies()[i],failed ? 0 : detail,failed);});
    return wheels[i][k];
}

V3 StreetSocket::at(float u,float v,float depth) const {
    const float x=clamp((u+1)*6,0,11.999f), y=clamp(v*2,0,1.999f);
    const std::size_t i=std::size_t(x),j=std::size_t(y);
    const float s=x-float(i),t=y-float(j);
    return lerp(lerp(skin[i][j],skin[i+1][j],s),lerp(skin[i][j+1],skin[i+1][j+1],s),t)+inward*depth;
}
void streetOptic(Geo g,const StreetSocket& socket,Optic kind,bool rear,float side,float grow,float depth,Mat m) {
    const auto strip=[&](V2 low,V2 high) {
        const V2 more{.5f*(grow-1)*std::min(.2f,high.x-low.x),.5f*(grow-1)*(high.y-low.y)};
        lens(g,socket,side,{std::max(-1.f,low.x-more.x),low.y-more.y},high+more,depth,m);
    };
    const auto disc=[&](V2 at,float radius,float room) { // At most as wide as its room in U.
        // Round to the eye, and as curved as the glass before it.
        const V3 out=-V3{socket.inward.x,side*socket.inward.y,0};
        const float wide=socket.height/len(socket.at(at.x+.1f,at.y,0)-socket.at(at.x-.1f,at.y,0))*.2f;
        const auto point=[&](V2 d) {
            const V3 p=socket.at(at.x+d.x*wide,at.y+d.y,depth);
            return V3{p.x,side*p.y,p.z};
        };
        radius=grow*std::min(radius,room/wide);
        const V3 center=point({});
        const auto hub=g.vertex(center,out,{},m);
        constexpr int sides=12;
        for (int i=0;i<=sides;++i) {
            const V3 p=point(dir(Tau*float(i)/sides)*radius);
            const auto rim=g.vertex(p,out+.3f*unit(p-center),{},m);
            if (i) rear!=(side>0) ? g.face(hub,rim-1,rim) : g.face(hub,rim,rim-1);
        }
    };
    switch (kind) {
    case Optic::Slim:
        if (rear) {strip({.05f,.56f},{.80f,.86f}); strip({.05f,.16f},{.52f,.34f});}
        else {disc({.28f,.56f},.30f,.15f); disc({.58f,.56f},.30f,.15f); strip({.04f,.06f},{.80f,.17f});}
        break;
    case Optic::Round:
        if (rear) {disc({.22f,.5f},.36f,.18f); disc({.61f,.5f},.36f,.18f);}
        else disc({.42f,.5f},.44f,.40f);
        break;
    case Optic::Square:
        strip({.05f,.14f},{.42f,.86f});
        strip({.47f,.14f},{.80f,.86f});
        break;
    case Optic::Stack:
        if (rear) {strip({.10f,.54f},{.80f,.94f}); strip({.10f,.06f},{.80f,.30f});}
        else {disc({.42f,.73f},.21f,.40f); disc({.42f,.27f},.21f,.40f);}
        break;
    case Optic::Bar:
        // A thin line on the paint joins the two housings, the lit one over the dark one.
        strip({0,rear ? .34f : .42f},{.80f,rear ? .70f : .68f});
        depth=.25f*depth-.022f;
        strip({-1.f,.42f},{0,.62f});
        break;
    }
}
void streetBlinker(Geo g,const StreetSocket& socket,float side,float depth,Mat m) {
    lens(g,socket,side,{.85f,.12f},{.975f,.88f},depth,m);
}
const StreetLamps& streetLamps(int body) {
    static const auto all=[] {
        std::array<StreetLamps,MostBodies> result{};
        for (std::size_t k=0;k<streetBodies().size();++k) {
            const Hull hull(streetBodies()[k]);
            const auto& b=hull.b;
            for (bool rear:{false,true}) {
                StreetSocket& socket=rear ? result[k].stop : result[k].head;
                const float in=hull.across(rear ? b.stop.x : b.lamp.x,rear), out=hull.at(rear ? b.stop.y : b.lamp.y), center=rear ? hull.end : 0.f;
                for (std::size_t i=0;i<socket.skin.size();++i) {
                    const float u=float(i)/6-1, s=u<0 ? lerp(in,center,-u) : lerp(in,out,u);
                    for (std::size_t j=0;j<3;++j) socket.skin[i][j]=hull.wall(s,lerp(hull.seam(s,4),hull.seam(s,5),.5f*float(j)));
                }
                V2 n;
                hull.plan(lerp(in,out,.5f),&n);
                socket.inward=-unit(V3{2*n.x,n.y,0});
                socket.height=len(socket.at(.4f,1,0)-socket.at(.4f,0,0));
            }
            StreetLamps& lamps=result[k];
            lamps.plates={plateAt(hull,false),plateAt(hull,true)};
            const float u=b.end==Tail::Boot || b.end==Tail::Bed ? .90f : .965f;
            lamps.high=hull.cabin(Pi,u)-V3{.012f,0,0};
            lamps.highUp=unit(hull.cabin(Pi,u)-hull.cabin(Pi,u-.05f))*.014f;
            lamps.highHalf=.17f;
            if (b.end==Tail::Box) lamps.high={-hull.c.length+.004f,0,hull.c.roof-.05f}, lamps.highUp={0,0,.014f};
            const float s=hull.at(hull.c.axle-hull.arch-.05f);
            lamps.repeater=hull.wall(s,b.waist+.06f);
        }
        return result;
    }();
    return all[std::size_t(body)];
}
} // namespace night

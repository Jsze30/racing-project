#include "NSMesh.h"

namespace night {
namespace {

constexpr float Shelf = 6.f-.26f; // Clear the crown, gutter and slab seams.
constexpr Mat Paving{0x595c60,.54f,0,0,Surface::Concrete};
constexpr Mat Basin{0x163441,.16f,.28f,0,Surface::Water};
constexpr Mat Granite{0x424a50,.81f};
constexpr Mat Caisson{0x757977,.66f,0,0,Surface::Concrete};

void rectangle(Geo g,V2 a,V2 b,float z,Mat m) {
    if (a.x>=b.x || a.y>=b.y) return;
    float scale=m.surface==Surface::Water ? 1/12.f : 1/6.f;
    g.quad({a,z},{b.x,a.y,z},{b,z},{a.x,b.y,z},m,(b-a)*scale,a*scale);
}

// Always search from dry to wet, including on shared cell edges.
V2 tideLine(V2 dry,V2 wet) {
    for (int i=0;i<18;++i) {
        V2 p=(dry+wet)*.5f;
        if (waterAt(p)) wet=p;
        else dry=p;
    }
    return (dry+wet)*.5f;
}

void glints(Geo g,V2 center,V2 across,float width,float depth,RGB color,int count,Rng& rng) {
    for (int i=0;i<count;++i) {
        float t=rng.value();
        V2 p=center+across*rng.range(-width,width)+right(across)*(t*depth);
        V2 u=across*rng.range(.22f,1.8f), v=right(across)*rng.range(.035f,.17f);
        g.quad({p-u,.035f},{p-v,.035f},{p+u,.035f},{p+v,.035f},
               lit(color,rng.range(.12f,.65f)*(1-.75f*t)));
    }
}

void riprap(Geo g,float length,int detail,Rng& rng) {
    int count=std::max(1,int(length/(detail==2 ? 5 : 2.6f)));
    for (int i=0;i<count;++i) {
        float size=rng.range(2.5f,4.8f);
        V3 peak{length*(i+.5f)/count,rng.range(-2.f,-.4f),size*rng.range(.8f,1.45f)};
        V3 foot{peak.x,-1.2f,-.6f};
        Mat stone{mixColor(0x353e45,0x646967,rng.value()),.71f};
        V3 a=foot+V3{size,0,0};
        for (int j=1;j<=5;++j) {
            V3 b=foot+V3{dir(j*Tau/5)*size,0};
            g.tri(a,b,peak,stone);
            a=b;
        }
    }
}

void mooringPost(Geo g) {
    g.box({0,0,.055f},{.72f,.54f,.11f},steel(0x333c42));
    g.cone({0,0,.11f},{0,0,.55f},.2f,.15f,steel(0xd5973d),8,false);
    g.tube({-.29f,0,.53f},{.29f,0,.53f},.12f,steel(0xe4a649),8);
}

// The dry polygon runs from a to b. Negative local Y faces the channel.
void seawall(Geo g,V2 a,V2 b,int detail) {
    float length=len(b-a);
    if (length<.001f) return;
    Geo wall=g.local({a,0},heading(b-a));
    V2 mid=(a+b)*.5f;
    bool rock=mid.y>=2080 || (mid.y>=1790 && std::abs(mid.x)<395);
    Rng rng{mixBits(unsigned(std::lround(mid.x*11+mid.y*31+120000)))};
    auto band=[&](float low,float high,Mat m) {
        wall.quad({0,0,low},{length,0,low},{length,0,high},{0,0,high},m,
                  {length/5,(high-low)/5});
    };
    if (rock) {
        band(-.4f,Shelf,Granite);
        if (length>1) riprap(wall,length,detail,rng);
        return;
    }
    if (detail==2) {
        band(-.4f,Shelf,Caisson);
        return;
    }
    band(-.4f,1.28f,{0x334744,.33f});
    band(1.28f,Shelf-.35f,Caisson);
    band(Shelf-.35f,Shelf,{0xaca99a,.48f});
    if (length<5) return;
    wall.box({length*.5f,0,Shelf+.065f},{length-.06f,.62f,.16f},Caisson);
    wall.box({length*.5f,-.2f,2.9f},{.55f,.46f,5.6f},rubber(0x222b30));
    if (detail==0) {
        mooringPost(wall.local({length*.5f,.85f,Shelf}));
        for (float z : {1.65f,4.8f})
            wall.box({length*.5f,-.24f,z},{.66f,.5f,.12f},steel());
        wall.box({length*.5f,-.32f,Shelf+.06f},{1.1f,.04f,.13f},{0xe4af58,.4f});
    }
}

void shorePolygon(Geo g,V2* points,int count,bool wet) {
    // A shoreline lying exactly on a cell boundary can collapse one polygon.
    int n=0;
    for (int i=0;i<count;++i)
        if (!n || len2(points[i]-points[n-1])>1e-7f) points[n++]=points[i];
    if (n>1 && len2(points[n-1]-points[0])<1e-7f) --n;
    if (n<3) return;
    count=n;
    float h=wet ? 0 : Shelf;
    float scale=wet ? 1/12.f : 1/6.f;
    std::uint32_t base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int i=0;i<count;++i)
        g.vertex({points[i],h},Up,points[i]*scale,wet ? Basin : Paving);
    for (int i=2;i<count;++i)
        if (cross(points[i-1]-points[0],points[i]-points[0])>1e-5f)
            g.face(base,base+i-1,base+i);
}

// Refine corners without subdividing the straight reclaimed waterfront.
void coast(Geo g,V2 lo,V2 hi,int detail) {
    const V2 p[]={lo,{hi.x,lo.y},hi,{lo.x,hi.y}};
    bool wet[]={waterAt(p[0]),waterAt(p[1]),waterAt(p[2]),waterAt(p[3])};
    V2 mid=(lo+hi)*.5f;
    int changes=0;
    bool uniform=waterAt(mid)==wet[0];
    for (int i=0;i<4;++i) {
        changes+=wet[i]!=wet[(i+1)%4];
        if (waterAt((p[i]+p[(i+1)%4])*.5f)!=wet[0]) uniform=false;
    }
    if (!changes && uniform) {
        rectangle(g,lo,hi,wet[0] ? 0 : Shelf,wet[0] ? Basin : Paving);
        return;
    }
    float size=std::max(hi.x-lo.x,hi.y-lo.y);
    auto split=[&] {
        coast(g,lo,mid,detail);
        coast(g,{mid.x,lo.y},{hi.x,mid.y},detail);
        coast(g,mid,hi,detail);
        coast(g,{lo.x,mid.y},{mid.x,hi.y},detail);
    };
    if (size>16 || (changes!=2 && size>1)) {
        split();
        return;
    }
    if (changes!=2) {
        rectangle(g,lo,hi,wet[0] ? 0 : Shelf,wet[0] ? Basin : Paving);
        return;
    }
    V2 land[5],sea[5],a,b;
    int nl=0,ns=0;
    for (int i=0;i<4;++i) {
        int j=(i+1)%4;
        if (wet[i]) sea[ns++]=p[i];
        else land[nl++]=p[i];
        if (wet[i]==wet[j]) continue;
        V2 hit=wet[i] ? tideLine(p[j],p[i]) : tideLine(p[i],p[j]);
        if (len2(hit-p[i])<1e-6f) hit=p[i];
        if (len2(hit-p[j])<1e-6f) hit=p[j];
        land[nl++]=sea[ns++]=hit;
        if (wet[i]) b=hit;
        else a=hit;
    }
    V2 inward=right(unit(b-a))*.04f;
    V2 edge=(a+b)*.5f;
    if (size>1 && (waterAt(edge+inward) || !waterAt(edge-inward))) {
        split();
        return;
    }
    shorePolygon(g,land,nl,false);
    shorePolygon(g,sea,ns,true);
    seawall(g,a,b,detail);
}

bool openCut(Geo g,const City& city,const Cell& cell,V2 lo,V2 hi) {
    if (lo.y>0 || hi.y<0) return false;
    auto bucket=city.nearby.find(cellKey(cell.x,cell.y));
    if (bucket==city.nearby.end()) return false;
    for (Span span : bucket->second) {
        const Road& road=city.roads[span.road];
        if (road.deck!=Deck::Cutting) continue;
        // Meet the wing walls after the level junction returns.
        bool descending=road.path.front().z>road.path.back().z;
        float start=std::max(lo.x,descending ? road.at(18).x : road.path.front().x);
        float end=std::min(hi.x,descending ? road.path.back().x : road.at(road.length()-18).x);
        if (start>=end) continue;
        float width=road.halfWidth+1;
        rectangle(g,lo,{start,hi.y},Shelf,Paving);
        rectangle(g,{end,lo.y},hi,Shelf,Paving);
        rectangle(g,{start,lo.y},{end,-width},Shelf,Paving);
        rectangle(g,{start,width},{end,hi.y},Shelf,Paving);
        return true;
    }
    return false;
}

bool hasClearance(const City& city,V2 p) {
    int x=cellCoord(p.x),y=cellCoord(p.y);
    auto bucket=city.nearby.find(cellKey(x,y));
    if (bucket!=city.nearby.end()) {
        for (Span span : bucket->second) {
            const Road& r=city.roads[span.road];
            V2 a=r.path[span.segment].xy(),d=r.path[span.segment+1].xy()-a;
            V2 closest=a+d*sat(dot(p-a,d)/std::max(.001f,len2(d)));
            float radius=std::min(16.f,r.halfWidth+9);
            if (len2(closest-p)<radius*radius) return false;
        }
    }
    for (int j=y-1;j<=y+1;++j) {
        for (int i=x-1;i<=x+1;++i) {
            auto near=city.cells.find(cellKey(i,j));
            if (near==city.cells.end()) continue;
            for (Span span : near->second.spans) {
                const Road& road=city.roads[span.road];
                if (road.kind==Street::Ridge && len2(p-road.path[span.segment].xy())<27*27)
                    return false;
            }
            for (int id : near->second.lots) {
                const Lot& lot=city.lots[id];
                V2 delta=rotate(p-lot.base.xy(),-lot.yaw);
                if (std::abs(delta.x)<lot.size.x*.5f+4 && std::abs(delta.y)<lot.size.y*.5f+4)
                    return false;
            }
        }
    }
    return true;
}

// Bench the steep outer slopes below the pass. Each end independently
// feathers into the hillside, including where the wall crosses a tile edge.
void retainingWalls(Geo g,const City& city,const Cell& cell,int detail) {
    for (Span span : cell.spans) {
        const Road& r=city.roads[span.road];
        if (r.kind!=Street::Ridge || r.path[span.segment].z<40) continue;
        for (float side : {-1.f,1.f}) {
            auto profile=[&](int index) {
                V3 center=r.path[index];
                V2 normal=right(unit(r.tangent(r.arc[index]).xy()))*side;
                V2 outer=center.xy()+normal*22;
                float toe=terrainAt(outer)-.8f;
                float top=lerp(toe,center.z-.58f,smooth(2,4,center.z-toe));
                return std::array<V3,3>{{{outer,toe},{outer,top},{center.xy()+normal*10,center.z-.58f}}};
            };
            auto a=profile(span.segment),b=profile(span.segment+1);
            if (a[0].z==a[1].z && b[0].z==b[1].z) continue;
            if (side>0) std::swap(a,b);
            g.quad(a[0],b[0],b[1],a[1],Caisson,{1.5f,1});
            g.quad(a[1],b[1],b[2],a[2],Granite);
            if (detail==0 && a[1].z-a[0].z>2)
                g.beam(a[0],a[1],.28f,.34f,Caisson);
        }
    }
}

void fir(Geo g,V3 base,float h,int detail,Rng& rng) {
    float width=h*rng.range(.14f,.24f);
    Mat needles{mixColor(0x162e2b,0x345046,rng.value()),.89f};
    if (detail==2) {
        g.cone(base-Up*1.5f,base+Up*h,width,0,needles,5,false);
        return;
    }
    g.tube(base-Up,base+Up*(h*.44f),h*.016f,{0x423a30,.89f},5,false);
    for (int layer=0;layer<3;++layer) {
        float f=layer*.32f;
        V3 a=base+Up*(h*(.16f+f*.58f));
        V3 b=base+Up*(h*(.68f+f*.5f));
        Geo crown=g.local(a,layer*.83f);
        crown.cone({},b-a,width*(1-.72f*f),0,{tint(needles.color,.84f+.32f*f),.84f},detail ? 5 : 8,false);
    }
}

void grove(Geo g,const City& city,V3 a,V3 b,V3 c,V3 d,int detail,Rng& rng) {
    float u=rng.range(.12f,.88f),v=rng.range(.12f,.88f);
    V3 p=a+(b-a)*u+(d-a)*v+(a+c-b-d)*std::min(u,v);
    if (p.z<8 || std::abs(b.z-d.z)>11 || !hasClearance(city,p.xy())) return;
    // Leave the view from the summit turnout down to Crown open.
    if (p.y>-1335 && std::abs(p.x+1280)<140) return;
    float h=rng.range(7,18);
    if (detail<2 || h>13) fir(g,p,h,detail,rng);
}

const Road* northBore(const City& city,const Cell& cell) {
    // A portal's rock apron can extend into the cell above or below the road.
    for (int y=cell.y-1;y<=cell.y+1;++y) {
        auto bucket=city.nearby.find(cellKey(cell.x,y));
        if (bucket==city.nearby.end()) continue;
        for (Span span : bucket->second) {
            const Road& road=city.roads[span.road];
            if (road.deck!=Deck::Tunnel || road.kind!=Street::Express) continue;
            for (V3 end : {road.path.front(),road.path.back()})
                if (cellCoord(end.x)==cell.x) return &road;
        }
    }
    return nullptr;
}

// Two independent rows of rock at each mouth leave a vertical face with an
// opening for the lining. A continuous height field here would seal the bore.
void portalFace(Geo g,V3 lowA,V3 lowB,V3 highA,V3 highB,V3 end,float width,bool west) {
    auto piece=[&](V3 a,V3 b,V3 c,V3 d) {
        if (west) g.quad(b,a,d,c,Granite);
        else g.quad(a,b,c,d,Granite);
    };
    float start=sat((end.y-width-lowA.y)/(lowB.y-lowA.y));
    float finish=sat((end.y+width-lowA.y)/(lowB.y-lowA.y));
    V3 l=lerp(lowA,lowB,start),r=lerp(lowA,lowB,finish);
    V3 u=lerp(highA,highB,start),v=lerp(highA,highB,finish);
    if (start>0) piece(lowA,l,u,highA);
    if (finish<1) piece(r,lowB,highB,v);
    if (finish>start) {
        piece(l,r,{r.xy(),end.z-.3f},{l.xy(),end.z-.3f});
        piece({l.xy(),end.z+7.5f},{r.xy(),end.z+7.5f},v,u);
    }
}

void upland(Geo g,const City& city,const Cell& cell,V2 lo,V2 hi,int detail) {
    constexpr int N=16;
    constexpr float Step=CellSize/N;
    const Road* bore=northBore(city,cell);
    V3 end{};
    bool west=false;
    int seam=-1;
    if (bore) {
        west=cellCoord(bore->path.front().x)==cell.x;
        end=west ? bore->path.front() : bore->path.back();
        if (lo.y<end.y+75 && hi.y>end.y-75)
            seam=int(std::round((end.x-lo.x)/Step));
    }
    V3 grid[N+1][N+2];
    int last=N+(seam>=0);
    bool flat=true;
    for (int j=0;j<=N;++j) {
        float y=lerp(lo.y,hi.y,float(j)/N);
        for (int i=0;i<=last;++i) {
            int column=i-(seam>=0 && i>seam);
            V2 p{lo.x+column*Step,y};
            bool lip=column==seam;
            if (lip && std::abs(y-end.y)<84) p.x=end.x;
            V2 probe=p;
            if (lip && std::abs(y-end.y)<75) probe.x+=(i==seam ? -.01f : .01f);
            float z=terrainAt(probe)-.26f;
            grid[j][i]={p,z};
            if (z!=Shelf) flat=false;
        }
    }
    if (flat) {
        rectangle(g,lo,hi,Shelf,Paving);
        return;
    }

    std::uint32_t ids[N+1][N+2];
    for (int j=0;j<=N;++j) {
        for (int i=0;i<=last;++i) {
            V3 p=grid[j][i];
            V3 dx=grid[j][i==last || i==seam ? i : i+1]-grid[j][i==0 || i==seam+1 ? i : i-1];
            V3 dy=grid[std::min(j+1,N)][i]-grid[std::max(j-1,0)][i];
            V3 normal=unit(cross(dx,dy),Up);
            RGB color=mixColor(Paving.color,0x34493e,smooth(6,18,p.z));
            color=mixColor(color,Granite.color,smooth(.94f,.55f,normal.z));
            ids[j][i]=g.vertex(p,normal,p.xy()/6,{color,.78f,0,0,Surface::Concrete});
            if (!i || !j) continue;
            V3 a=grid[j-1][i-1],b=grid[j-1][i],d=grid[j][i-1];
            if (i-1==seam) {
                if (west) portalFace(g,a,d,b,p,end,bore->halfWidth+1,true);
                else portalFace(g,b,p,a,d,end,bore->halfWidth+1,false);
                continue;
            }
            g.face(ids[j-1][i-1],ids[j-1][i],ids[j][i]);
            g.face(ids[j-1][i-1],ids[j][i],ids[j][i-1]);
        }
    }
    Rng seed{mixBits(cellKey(cell.x,cell.y)^0x97b31u)};
    for (int j=1;j<=N;++j) {
        for (int i=1;i<=last;++i) {
            if (i-1==seam) continue;
            V3 a=grid[j-1][i-1],b=grid[j-1][i],p=grid[j][i],d=grid[j][i-1];
            Rng rng{seed.next()};
            if (rng.value()<.17f) grove(g,city,a,b,p,d,detail,rng);
        }
    }
}

// A low working tug, with a raised bow and forward wheelhouse.
void tug(Geo g,RGB paint,int detail) {
    const V3 sheer[]={{-9,-2.4f,2},{-6,-3.3f,2},{4,-3.3f,2.3f},{8,-2.1f,2.8f},{10,0,3.1f},
                      {8,2.1f,2.8f},{4,3.3f,2.3f},{-6,3.3f,2},{-9,2.4f,2}};
    for (int i=0;i<9;++i) {
        V3 a=sheer[i],b=sheer[(i+1)%9];
        g.quad({a.xy()*.85f,-.6f},{b.xy()*.85f,-.6f},b,a,{paint,.36f,.36f});
        g.tri(a,b,{0,0,2.1f},steel(0x424e51));
        if (!detail) g.beam(a,b,.2f,.22f,rubber());
    }
    g.box({2,0,3.03f},{6.7f,4.8f,1.95f},{0xd7d4bf,.42f});
    g.box({2.65f,0,4.65f},{4.3f,4.2f,1.36f},lit(0xffcb86,.86f));
    g.box({2.65f,0,5.43f},{4.9f,4.8f,.24f},steel(0xc8c6b9));
    g.box({-2.2f,0,3.7f},{1.2f,1.8f,3.2f},steel(paint));
    if (detail==2) return;
    for (float side : {-1.f,1.f}) {
        for (float x : {.55f,1.9f,3.35f,4.75f})
            g.box({x,side*2.1f,4.65f},{.16f,.16f,1.4f},steel(0x344046));
        g.box({2.7f,side*2.23f,5.64f},{.46f,.23f,.23f},lit(side<0 ? 0xf2432d : 0x46e29a,2));
        if (!detail) {
            for (float x : {-5.f,-2.f,1.f})
                g.torus({x,side*3.28f,1.35f},{0,1,0},.5f,.17f,rubber(),10,5);
            g.beam({-5.8f,side*3,2.75f},{-.9f,side*3,2.97f},.065f,.065f,steel());
            for (float x : {-5.8f,-3.4f,-.9f})
                g.beam({x,side*3,2},{x,side*3,3},.065f,.065f,steel());
        }
    }
    g.box({-2.2f,0,5.31f},{1.26f,1.9f,.36f},steel(0x26333b));
    g.beam({2,0,5.5f},{1,0,9},.18f,.18f,steel());
    g.beam({1.55f,-1.55f,7.1f},{1.55f,1.55f,7.1f},.13f,.13f,steel());
    g.box({1,0,9.06f},{.23f,.23f,.22f},lit(0xffeac9,3));
}

void berths(Geo g,V2 lo,V2 hi,int detail) {
    // Survey marks on the landward side of deep berths, outside the ferry circuits.
    constexpr V2 marks[]={{-840,1090},{-860,1590},{-900,1910},{-890,620},{-770,-85},
                          {800,-260},{900,560},{900,740},{770,1090},{770,1540},
                          {350,1190},{350,1580},{-345,1540}};
    for (V2 mark : marks) {
        if (mark.y<lo.y || mark.y>=hi.y || mark.x<lo.x-180 || mark.x>hi.x+180) continue;
        float sign=waterAt(mark+V2{180,0}) ? 1.f : -1.f;
        auto edge=[&](V2 p) { return tideLine(p,p+V2{180*sign,0}); };
        if (waterAt(mark) || !waterAt(mark+V2{180*sign,0})) continue;
        V2 p=edge(mark);
        if (p.x<lo.x || p.x>=hi.x) continue;
        V2 axis=unit(edge(mark+V2{0,5})-edge(mark-V2{0,5}))*sign;
        Geo pier=g.local({p,0},heading(axis));
        Rng rng{mixBits(unsigned(mark.y+900)*31+unsigned(mark.x+1100))};
        pier.box({0,-15,1.16f},{7.4f,30,.82f},Caisson);
        pier.box({0,-30,1.16f},{37,6,.82f},Caisson);
        pier.beam({0,1,Shelf},{0,-20,1.62f},3.5f,.28f,steel());
        tug(pier.local({3,-37,0}),rng.index(2) ? 0x993f2a : 0x265360,detail);
        for (float x : {-17.f,17.f}) {
            pier.box({x,-30,1.64f},{.66f,.66f,4.4f},steel(0x444945));
            pier.box({x,-30,4},{.62f,.62f,.36f},lit(0xffbc62,2.4f));
            if (detail<2) glints(pier,{x,-35},{1,0},1.3f,-19,0xffac53,detail ? 6 : 16,rng);
        }
        if (detail==2) continue;
        for (float x : {-15.f,-7.f,7.f,15.f}) {
            pier.tube({x,-32,-.5f},{x,-32,1.8f},.35f,steel(),6);
            if (!detail) mooringPost(pier.local({x,-32,1.8f}));
        }
        for (float side : {-1.f,1.f}) {
            pier.beam({1.63f*side,1,Shelf+1},{1.63f*side,-20,2.62f},.08f,.08f,steel());
            for (int i=0;i<6;++i) {
                V3 a=lerp(V3{side*1.63f,1,Shelf},V3{side*1.63f,-20,1.62f},i*.2f);
                pier.beam(a,a+Up,.075f,.075f,steel());
            }
        }
        pier.beam({-5,-35,2},{-15,-32,2.22f},.065f,.065f,{0xb2a485});
        pier.beam({11,-35,2.8f},{15,-32,2.22f},.065f,.065f,{0xb2a485});
        glints(pier,{6,-41},{1,0},2.4f,-15,0xffcd92,detail ? 8 : 22,rng);
    }
}

void garageBase(Geo g,int detail) {
    // Continue the launch apron under the camera, behind the first road row.
    g.box({-9,0,-.18f},{18,9,.34f},Caisson);
    for (float side : {-1.f,1.f}) {
        g.box({-8,side*4.35f,.085f},{20,.36f,.2f},steel(0x454d52));
        if (detail==2) continue;
        g.box({-9,side*3.63f,-.005f},{17.85f,.12f,.012f},{0xd5c388});
        for (int i=0;i<6;++i)
            g.box({-1.5f-i*3,side*4.35f,.189f},{1.6f,.34f,.012f},{0xeeb455});
    }
    if (!detail) {
        g.box({-.52f,0,-.006f},{.38f,8.25f,.012f},steel(0x30383d));
        for (int i=-22;i<=22;++i)
            g.box({-.52f,i*.18f,.003f},{.34f,.045f,.01f},steel(0x788086));
    }
}

void headlands(Geo g,V2 lo,V2 hi) {
    auto ridge=[&](V2 a,V2 b,V2 out) {
        auto summit=[&](V2 p) {
            float s=p.x+p.y;
            float h=190+84*std::sin(s*.005f)+55*std::sin(s*.013f)+29*std::sin(s*.041f);
            V2 offset=out;
            if (p.y==-2700 && std::abs(p.x)==3200)
                offset={std::copysign(1.f,p.x),-1};
            return V3{p+offset*470,h};
        };
        V3 l=summit(a),r=summit(b);
        g.quad({a,Shelf},{b,Shelf},r,l,{0x283842,.93f});
        g.quad(l,r,r+V3{r.xy()-b,-75},l+V3{l.xy()-a,-75},{0x1c3038,.87f});
    };
    if (lo.y==-2700) ridge({hi.x,lo.y},lo,{0,-1});
    if (lo.x==-3200) ridge(lo,{lo.x,hi.y},{-1,0});
    if (hi.x==3200) ridge(hi,{hi.x,lo.y},{1,0});
    if (hi.y==2700) {
        rectangle(g,{lo.x,hi.y},{hi.x,hi.y+2400},0,Basin);
        V2 a{lo.x,hi.y},b=hi;
        if (waterAt(a) && waterAt(b)) return;
        if (waterAt(a)) a=tideLine(b,a);
        if (waterAt(b)) b=tideLine(a,b);
        g.quad({b,0},{a,0},{a,Shelf},{b,Shelf},Granite);
    }
}

} // namespace

void terrainGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    Geo g{out.mesh};
    V2 lo{cell.x*CellSize,std::max(-2700.f,cell.y*CellSize)};
    V2 hi{(cell.x+1)*CellSize,std::min(2700.f,(cell.y+1)*CellSize)};
    if (lo.x>=3200 || hi.x<=-3200 || hi.y<=lo.y) return;
    if (lo.y<-896 || (lo.y<-340 && (lo.x<-2800 || hi.x>2800))) {
        upland(g,city,cell,lo,hi,detail);
        retainingWalls(g,city,cell,detail);
    } else if (!openCut(g,city,cell,lo,hi)) {
        coast(g,lo,hi,detail);
        berths(g,lo,hi,detail);
        if (detail<2) {
            Rng rng{mixBits(cellKey(cell.x,cell.y)^0x4218du)};
            for (int i=0;i<(detail ? 3 : 9);++i) {
                V2 p=lo+V2{rng.range(12,116),rng.range(12,103)};
                if (p.y+12<hi.y && waterAt(p) && waterAt(p+V2{0,12}))
                    glints(g,p,{1,0},7,10,0x729aa9,detail ? 3 : 7,rng);
            }
        }
    }
    if (cell.x==cellCoord(city.garage.p.x) && cell.y==cellCoord(city.garage.p.y))
        garageBase(g.local(city.garage.p,city.garage.yaw),detail);
    headlands(g,lo,hi);
}

} // namespace night

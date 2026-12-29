#include "NSPlanting.h"
#include "NSMesh.h"
#include "NSSkyport.h"
#include "NSSpeedway.h"
#include <map>
#include <numeric>

namespace night {
namespace {

constexpr float CoastStep = 16.f;
constexpr float Bank=7; // Reach of the Skyport's rubble slope beyond the edge of the turf.
constexpr float Foot=-3; // Walls reach this deep, below every trough of the waves.
constexpr Mat Basin{0x163441,.16f,.28f,0,Surface::Water};
constexpr Mat Granite{0x424a50,.81f};
constexpr Mat Caisson{0x757977,.66f,0,0,Surface::Concrete};

constexpr Mat bedrock(RGB color,float rough) { return {color,rough,0,0,Surface::Rock}; }
constexpr float Grain=1/3.2f;
constexpr float pavingGrain(const Mat& m) {return m.surface==Surface::Asphalt ? 1/4.f : 1/6.f;}

// Preserve the diagonal of the visible surface, including on twisted banks.
void groundQuad(Cell& cell,V3 a,V3 b,V3 c,V3 d) {
    cell.ground.push_back({a,b,c});
    cell.ground.push_back({a,c,d});
}

// A fixture has a level top and bottom. Break up sloping panels so their
// common solid interval follows the rock without projecting above it.
void retainingFace(Geo g,V3 a,V3 b,V3 c,V3 d,float thickness) {
    float change=std::max(std::abs(b.z-a.z),std::abs(c.z-d.z));
    int count=std::max(1,int(std::ceil(change/.5f)));
    V2 axis=(b-a).xy();
    float length=len(axis)/count;
    if (length<.01f) return;
    Geo wall=g.local({a.xy(),0},heading(axis));
    for (int i=0;i<count;++i) {
        float lo=float(i)/count,hi=float(i+1)/count;
        float bottom=std::max(lerp(a.z,b.z,lo),lerp(a.z,b.z,hi));
        float top=std::min(lerp(d.z,c.z,lo),lerp(d.z,c.z,hi));
        if (top-bottom>.25f)
            wall.fixture({length,thickness},top-bottom,{(i+.5f)*length,0,bottom});
    }
}

constexpr float YardPaving=-6.f-float(Cover::Count);

// Grass covers the Skyport, and the city's last row of cells along the sound where nobody works.
bool turfed(V2 p) {return p.y>=CityEdge || (p.y>=CityEdge-CellSize && forecourt(p).metal!=YardPaving);}

void rectangle(Geo g,V2 a,V2 b,float z,Mat m) {
    if (a.x>=b.x || a.y>=b.y) return;
    if (g.mesh.layout) {
        groundQuad(*g.mesh.layout,g.frame.point({a,z}),g.frame.point({b.x,a.y,z}),
                   g.frame.point({b,z}),g.frame.point({a.x,b.y,z}));
        return;
    }
    float scale=m.surface==Surface::Water ? 1/12.f : pavingGrain(m);
    if (m.surface!=Surface::Water && turfed((a+b)*.5f)) {
        const V2 origin{2*std::floor(a.x*.5f),2*std::floor(a.y*.5f)};
        g.quad({a,z},{b.x,a.y,z},{b,z},{a.x,b.y,z},MownGrass,(b-a)*TurfGrain,(a-origin)*TurfGrain);
        return;
    }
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

void outcrop(Geo g,float width,float depth,float height,Rng& source,int detail,float shelter=0);

// A rock in the water. Boats run into it, a little inside its uneven sides.
void shoreRock(Geo g,float width,float depth,float height,Rng& rng,int detail) {
    if (g.fixture({1.7f*width,1.7f*depth},.88f*height+1,{0,-depth,-1})) rng.next(); // Leaves the next rock as it is drawn.
    else outcrop(g,width,depth,height,rng,detail);
}

// Loose rock tipped along the coast. The foot of it stays in the splash zone.
void riprap(Geo g,float length,int detail,Rng& rng) {
    const int count=std::max(1,int(length/(detail==2 ? 5 : 2.6f)));
    for (int i=0;i<count;++i) {
        const float size=rng.range(2.5f,4.8f),y=rng.range(-2.f,-.4f),height=size*rng.range(.8f,1.45f);
        Rng shape{rng.next()};
        shoreRock(g.local({length*(float(i)+.5f)/float(count),y-size*.9f,-.6f},Pi+shape.range(-.4f,.4f)),
                size*.62f,size*.74f,height*.62f,shape,detail);
        if (detail) continue;
        const float small=size*shape.range(.22f,.36f);
        shoreRock(g.local({length*(float(i)+shape.range(.7f,1.3f))/float(count),y-size*shape.range(.9f,1.3f),-.6f},shape.range(0,Tau)),
                small,small*.8f,small*1.2f,shape,detail);
    }
}

// Armour stone on the bank around the reclaimed island: blocks bedded in courses down to the tide.
void armourStone(Geo g,float length,int detail,Rng& rng) {
    if (detail==2) return;
    const float pitch=detail ? 4.6f : 2.7f;
    const int count=std::max(1,int(length/pitch));
    for (int row=0;row<(detail ? 2 : 3);++row) {
        const float t=(row+.5f)/(detail ? 2 : 3);
        for (int i=0;i<count;++i) {
            const float width=pitch*rng.range(.42f,.66f),depth=width*rng.range(.6f,.95f);
            const float fall=sat(t+rng.range(-.13f,.13f)); // Tipped, not laid in rows.
            const V3 foot{length*(i+rng.range(.1f,.9f))/count,-Bank*fall-depth,lerp(Shelf-.35f,-.5f,fall)-.2f};
            shoreRock(g.local(foot,Pi+rng.range(-.5f,.5f)),width,depth,width*rng.range(.5f,.85f),rng,detail);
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
    const bool reclaimed=mid.y>CityEdge;
    if (rock) {
        // Project across the coast so the tile does not restart at each tide sample.
        V2 axis=std::abs(b.x-a.x)>std::abs(b.y-a.y) ? V2{.36f,0} : V2{0,.36f};
        float offset=std::floor(dot(a,axis));
        auto edge=[&](V2 p,float x) {
            float u=dot(p,axis)-offset;
            float salt=.5f+.5f*std::sin(p.x*.17f+p.y*.11f);
            RGB stone=mixColor(0x66777d,0xa39e8e,salt);
            auto foot=wall.vertex({x,0,Foot},{0,-1,0},{u,Foot*Grain},bedrock(0x374745,.22f));
            wall.vertex({x,0,Shelf},{0,-1,0},{u,Shelf*Grain},bedrock(stone,.57f));
            return foot;
        };
        auto l=edge(a,0),r=edge(b,length);
        wall.face(l,r,r+1);
        wall.face(l,r+1,l+1);
        if (reclaimed) {
            // The rubble slope stands in front of the wall, which closes the wedge at each corner.
            const V3 out=unit(V3{0,-Shelf,Bank});
            auto toe=[&](V2 p,float x) {
                const float u=dot(p,axis)-offset;
                const float run=Bank*(Shelf-Foot)/(Shelf+.8f);
                const auto low=wall.vertex({x,-run,Foot},out,{u,-run*.36f},bedrock(0x3f4b49,.24f));
                wall.vertex({x,0,Shelf},out,{u,0},bedrock(0x868a82,.62f));
                return low;
            };
            const auto a0=toe(a,0),b0=toe(b,length);
            wall.face(a0,b0,b0+1);
            wall.face(a0,b0+1,a0+1);
            for (float top:{.4f,2.4f,4.4f}) { // The slope in steps, for whoever runs onto it.
                const float reach=Bank*(Shelf-top+.8f)/(Shelf+.8f);
                wall.fixture({length,reach},top-Foot,{length*.5f,-reach*.5f,Foot});
            }
            armourStone(wall,length,detail,rng);
        } else if (length>1) riprap(wall,length,detail,rng);
        return;
    }
    // Light the wall under the coping every fourth panel. Bake the pool
    // into the wall so it survives when the lens falls below one pixel.
    float along=std::abs(b.x-a.x)>std::abs(b.y-a.y) ? mid.x : mid.y;
    float low=detail==2 ? Foot : 1.28f,high=detail==2 ? Shelf : Shelf-.35f;
    if (length>=CoastStep-1 && (int(std::floor(along/CoastStep))&3)==3) {
        auto point=[&](float x,float z,Mat m) {
            return wall.vertex({x,0,z},{0,-1,0},{x/5,(z-low)/5},m);
        };
        // Spread the same light over the taller distant panel.
        float x=length*.5f;
        float z=Shelf-.51f;
        auto glow=point(x,z,{0xe8ad72,.66f,0,1.3f/(high-low),Surface::Concrete});
        point(0,high,Caisson);
        point(0,low,Caisson);
        point(length,low,Caisson);
        point(length,high,Caisson);
        for (int i=1;i<=4;++i) wall.face(glow,glow+i,glow+i%4+1);
        for (float side : {-1.f,1.f}) {
            float center=x+side*1.1f;
            wall.quad({center-.7f,-.025f,z-.13f},{center+.7f,-.025f,z-.13f},
                      {center+.7f,-.025f,z+.13f},{center-.7f,-.025f,z+.13f},
                      {0xffbc62,.38f,0,3.2f,Surface::Concrete});
        }
    } else band(low,high,Caisson);
    if (detail==2) return;
    band(Foot,1.28f,{0x334744,.33f});
    band(Shelf-.35f,Shelf,{0xaca99a,.48f});
    if (length<5) return;
    wall.box({length*.5f,0,Shelf+.065f},{length-.06f,.62f,.16f},Caisson);
    wall.box({length*.5f,-.2f,2.9f},{.55f,.46f,5.6f},rubber(0x222b30));
    if (forecourt(mid).metal==YardPaving) {
        // The cranes roll on two rails, and nobody walks beyond the yellow line.
        const auto strip=[&](float y,float width,float lift,Mat m) {
            const float z=Shelf+lift;
            wall.quad({0,y-width*.5f,z},{length,y-width*.5f,z},{length,y+width*.5f,z},{0,y+width*.5f,z},m,{length/3.2f,width/3.2f});
        };
        for (float y:{2.6f,17.8f}) {
            if (waterAt(wall.frame.point({0,y+1,0}).xy()) || waterAt(wall.frame.point({length,y+1,0}).xy())) break;
            strip(y,.38f,.014f,{0x26292b,.8f,0,0,Surface::Concrete});
            strip(y,.08f,.024f,steel(0x9aa0a3,.3f));
            if (y<3) strip(4.3f,.16f,.014f,{0xd9a83a,.5f,0,.03f,Surface::Marking});
        }
    }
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
    const V2 middle=(points[0]+points[1]+points[2])/3;
    const Mat floor=wet ? Basin : forecourt(middle);
    const float scale=wet ? 1/12.f : pavingGrain(floor);
    const bool turf=!wet && turfed(middle);
    const V2 origin{2*std::floor(points[0].x*.5f),2*std::floor(points[0].y*.5f)};
    std::uint32_t base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int i=0;i<count;++i)
        turf ? g.vertex({points[i],h},Up,(points[i]-origin)*TurfGrain,MownGrass)
             : g.vertex({points[i],h},Up,points[i]*scale,floor);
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
    if (mid.y>CityEdge && hi.y-lo.y==CellSize) {
        // The Skyport's shore has bights narrower than a cell.
        for (float y=lo.y;y<=hi.y;y+=CoastStep)
            for (float x=lo.x;x<=hi.x;x+=CoastStep) if (waterAt({x,y})!=wet[0]) uniform=false;
    }
    for (int i=0;i<4;++i) {
        changes+=wet[i]!=wet[(i+1)%4];
        if (waterAt((p[i]+p[(i+1)%4])*.5f)!=wet[0]) uniform=false;
    }
    if (!changes && uniform) {
        rectangle(g,lo,hi,wet[0] ? 0 : Shelf,wet[0] ? Basin : forecourt(mid));
        return;
    }
    float size=std::max(hi.x-lo.x,hi.y-lo.y);
    auto split=[&] {
        coast(g,lo,mid,detail);
        coast(g,{mid.x,lo.y},{hi.x,mid.y},detail);
        coast(g,mid,hi,detail);
        coast(g,{lo.x,mid.y},{mid.x,hi.y},detail);
    };
    if (size>CoastStep || (changes!=2 && size>1)) {
        split();
        return;
    }
    if (changes!=2) {
        rectangle(g,lo,hi,wet[0] ? 0 : Shelf,wet[0] ? Basin : forecourt(mid));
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

// Only the horizontal basin and apron share corners across coastal leaves.
// Keep wall, rock and lamp vertices independent, even at the same position.
void shareShore(Mesh& mesh,std::size_t first,std::size_t start) {
    auto& vertices=mesh.vertices;
    if (vertices.size()<=first+4) return;
    std::vector<std::uint32_t> ids(vertices.size()-first);
    auto count=static_cast<std::uint32_t>(first);
    for (std::size_t i=first;i<vertices.size();++i) {
        const Vertex& v=vertices[i];
        std::uint32_t id=count;
        if (v.n.z==1 && (v.mat.surface==Surface::Water ||
                         (v.mat.surface==Surface::Concrete && v.p.z==Shelf))) {
            // Neighboring leaves are visited together. Bound the search
            // even if an irregular inlet forces the finest subdivision.
            const auto recent=count-std::min<std::size_t>(count-first,128);
            for (auto j=count;j>recent;--j) {
                const Vertex& other=vertices[j-1];
                if (v.mat.surface==other.mat.surface && v.mat.color==other.mat.color &&
                    other.n.z==1 && len2(v.p-other.p)==0 && len2(v.uv-other.uv)==0) {
                    id=j-1;
                    break;
                }
            }
        }
        if (id==count) vertices[count++]=v;
        ids[i-first]=id;
    }
    vertices.resize(count);
    for (auto& index : std::span{mesh.indices}.subspan(start)) index=ids[index-first];
}

// The two rows touching the bay crossing store the remaining shelf around
// each open cut. Inside those cells a missing triangle is an actual opening.
bool cutRow(int y) { return y==-1 || y==0; }

bool openCut(Geo g,const City& city,const Cell& cell,V2 lo,V2 hi,int detail) {
    if (!cutRow(cell.y) && lo.y<CityEdge) return false;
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
        const Mat paving=forecourt((lo+hi)*.5f);
        const float north=road.path.front().y-road.halfWidth-1,south=road.path.front().y+road.halfWidth+1;
        if (north>=hi.y || south<=lo.y) continue;
        // The Speedway's ramp starts close to its shore.
        if (lo.y>=CityEdge && g.mesh.layout!=&cell) coast(g,lo,{start,hi.y},detail);
        else rectangle(g,lo,{start,hi.y},Shelf,paving);
        rectangle(g,{end,lo.y},hi,Shelf,paving);
        rectangle(g,{start,lo.y},{end,std::max(lo.y,north)},Shelf,paving);
        rectangle(g,{start,std::min(hi.y,south)},{end,hi.y},Shelf,paving);
        return true;
    }
    return false;
}

// Trees keep away from the road, grass and bushes only from the pavement.
bool hasClearance(const City& city,V2 p,bool low=false) {
    if (launchRoom(p,3)) return false;
    int x=cellCoord(p.x),y=cellCoord(p.y);
    auto bucket=city.nearby.find(cellKey(x,y));
    if (bucket!=city.nearby.end()) {
        for (Span span : bucket->second) {
            const Road& r=city.roads[span.road];
            V2 a=r.path[span.segment].xy(),d=r.path[span.segment+1].xy()-a;
            V2 closest=a+d*sat(dot(p-a,d)/std::max(.001f,len2(d)));
            const float radius=low ? r.halfWidth+2 : std::min(16.f,r.halfWidth+9);
            if (len2(closest-p)<radius*radius) return false;
        }
    }
    auto inside=[&](const Lot& lot,float margin) {
        V2 delta=rotate(p-lot.base.xy(),-lot.yaw);
        return std::abs(delta.x)<lot.size.x*.5f+margin && std::abs(delta.y)<lot.size.y*.5f+margin;
    };
    for (const Lot& lot : city.civic)
        if (inside(lot,4)) return false;
    for (int j=y-1;j<=y+1;++j) {
        for (int i=x-1;i<=x+1;++i) {
            auto near=city.cells.find(cellKey(i,j));
            if (near==city.cells.end()) continue;
            if (!low) for (Span span : near->second.spans) {
                const Road& road=city.roads[span.road];
                if (road.kind==Street::Ridge && len2(p-road.path[span.segment].xy())<27*27)
                    return false;
            }
            for (int id : near->second.lots)
                if (city.lots[id].use!=Lot::Use::Infill && inside(city.lots[id],4)) return false;
            for (const Lot& lot : near->second.towers)
                if (inside(lot,7)) return false;
        }
    }
    return true;
}

// A limb seen from above. It leaves the trunk level and hangs under its own weight.
// A limb that hangs has a bend, the short ones near the top are straight.
void firLimb(Geo g,V3 joint,V3 limb,V3 spread,RGB color,int image,int parts) {
    const V2 uv{(image%4)*.25f+.002f,(image/4)*.25f+.002f};
    const auto start=static_cast<std::uint32_t>(g.mesh.vertices.size());
    const float reach=len(limb);
    const V3 up=unit(cross(limb,spread)*(cross(limb,spread).z<0 ? -1.f : 1.f)+limb*.5f);
    for (int i=0;i<=parts;++i) {
        const float t=float(i)/float(parts);
        const V3 spine=joint+limb*t+Up*(reach*(.10f*std::sin(Pi*t)-.10f*t*t));
        for (int side:{0,1})
            g.vertex(spine+spread*(side ? 1.f : -1.f),up,uv+V2{.246f*float(side),.246f*(1-t)},
                     {tint(color,.52f+.58f*t),.67f,0,.18f,Surface::Foliage});
        if (!i) continue;
        const auto v=start+std::uint32_t(2*i);
        g.face(v-2,v-1,v+1);
        g.face(v-2,v+1,v);
    }
}

} // namespace

// A whole plant on one upright sheet through its stem. Its leaves face away from the stem, so sheets that cross there
// are lit alike.
void plantSheet(Geo g,V3 foot,V3 peak,V3 across,int image,RGB color) {
    const V2 uv{(image%4)*.25f+.002f,(image/4)*.25f+.002f};
    const auto start=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int top:{0,1}) for (int side:{0,1})
        g.vertex((top ? peak : foot)+across*(side ? 1.f : -1.f),unit(across)*(side ? .85f : -.85f)+Up*.6f,
                 uv+V2{.246f*float(side),top ? 0.f : .246f},{tint(color,top ? 1.06f : image==Picture::Tuft ? .98f : .78f),.67f,0,.18f,Surface::Foliage});
    g.face(start,start+1,start+3);
    g.face(start,start+3,start+2);
}

// Grass or a bush of a size, on pictures that cross at the root.
void clump(Geo g,V3 foot,float size,int image,Rng& rng,int detail) {
    const float turn=rng.range(0,Pi),lean=rng.range(-.12f,.12f);
    const bool grass=image==Picture::Tuft;
    if (!grass && !detail && size>.75f) {
        g.leafCluster(foot+Up*(.46f*size),{size,size,.72f*size},0,mixColor(0x4f6b38,0x7a7f45,rng.value()),Rng{rng.next()},0);
        return;
    }
    const RGB tone=tint(grass ? mixColor(0xe9f0d8,0xf0dfae,rng.value()) : mixColor(0x96b09a,0xbfccac,rng.value()),rng.range(.82f,1.12f));
    for (int i=0;i<(grass ? 2 : 3);++i) {
        const V2 across=dir(turn+Pi*float(i)/(grass ? 2.f : 3.f));
        plantSheet(g,foot-Up*(.12f*size),foot+V3{across*(lean*size),(grass ? 2.f : 1.45f)*size},{across*size,0},image,tone);
    }
}

// Keep the trunk on one axis through the crest, even when the distant
// mesh drops the road bank and the root must reach the hillside below.
void fir(Geo g,V3 base,float h,int detail,Rng& source,int passLayers,float drop) {
    Rng rng{source.next()};
    float width=h*rng.range(.16f,.226f);
    float shade=rng.value();
    float angle=rng.range(0,Tau);
    V3 axis{dir(angle)*rng.range(-.065f,.065f)*h,h};
    float skirt=passLayers ? rng.range(.21f,.32f) : rng.range(.18f,.31f);
    V3 root=base-axis*((1.4f+drop)/h),leader=base+axis;
    float trunkRadius=h*(detail ? .016f : .018f);
    if (g.mesh.layout) {
        // Follow the lean and taper at bumper height. Only the lower stem is solid.
        V3 contact=base+axis*(.6f/h);
        float diameter=2*trunkRadius*(leader.z-contact.z)/(leader.z-root.z);
        g.fixture({diameter,diameter},base.z-root.z+std::min(2.4f,h*skirt),{contact.xy(),root.z});
        return;
    }
    const Mat bark{mixColor(0x3b3532,0x605043,shade),.77f,0,0,Surface::Concrete};
    // The limbs hide the stem from a little above the lowest ones.
    const V3 bare=base+axis*(skirt+.05f);
    const float taper=1-(bare.z-root.z)/(leader.z-root.z);
    if (!detail) g.cone(root,bare,trunkRadius,trunkRadius*taper,bark,5,false);
    else for (V2 side:{dir(angle),right(dir(angle))}) {
        const V3 foot{side*trunkRadius,0};
        g.quad(root-foot,root+foot,bare+foot*taper,bare-foot*taper,bark);
    }
    // The tree fills two thirds of its picture and its lowest limbs start an eighth above the lower edge.
    const RGB tone=mixColor(0xb4c9b8,0xf6f8dc,shade);
    const bool limbs=!detail && passLayers; // Only the trees of the pass stand right beside the road.
    const int image=Picture::Spruce+rng.index(2),sheets=limbs || detail==2 ? 2 : 3;
    const V3 foot=base+axis*(skirt-.15f),peak=base+axis*1.01f;
    for (int i=0;i<sheets;++i)
        plantSheet(g,foot,peak,{dir(angle+Pi*float(i)/float(sheets))*(width/(limbs ? .84f : .66f)),0},image,tint(tone,limbs ? .74f : .86f));
    if (!limbs) return;
    // Up close, limbs of their own stand around the sheets, which are the dark inside of the tree.
    const int layers=passLayers+5;
    for (int i=0;i<layers;++i) {
        const float t=(float(i)+rng.range(.05f,.45f))/float(layers);
        const float reach=width*(1.06f-.98f*t);
        const float turn=angle+1.9f*float(i);
        for (int k=0;k<5;++k) {
            const V2 out=dir(turn+Tau*float(k)/5+rng.range(-.3f,.3f));
            const float length=reach*rng.range(.76f,1.14f),roll=rng.range(-.55f,.55f);
            const V3 joint=base+axis*lerp(skirt,.97f,t+rng.range(0,.06f));
            firLimb(g,joint,{out*length,length*lerp(-.34f,.42f,t)},
                    {right(out)*(.5f*length*std::cos(roll)),.5f*length*std::sin(roll)},
                    tint(tone,rng.range(.80f,1.06f)*(.86f+.20f*t)),Picture::Limb+(i+k)%2,t<.4f ? 2 : 1);
        }
    }
}

namespace {

// Beyond the Northline yards the valley floor is a belt of wet ground
// and second-growth firs. Continue around the coast road into both passes.
float woodland(V2 p) {
    return std::max(smooth(-1190,-1580,p.y),
                    smooth(2820,3000,std::abs(p.x))*smooth(-480,-690,p.y));
}

// Grass where the undergrowth stands, bare soil between.
Mat openGround(V2 p) {
    const float moss=smooth(.20f,.44f,patchy(p,29));
    return {mixColor(0x6b5a43,0x42562f,moss),.84f+.08f*moss,0,0,Surface::Rock};
}

Mat valleySample(V2 p,Mat paving) {
    const float weight=smooth(.34f,.62f,woodland(p));
    if (weight==0) return paving;
    const Mat open=openGround(p);
    paving.rough=lerp(paving.rough,open.rough,weight);
    paving.color=mixColor(paving.color,open.color,weight);
    return paving;
}

// Sample the same 32 m color field on the 8 m slope grid. Otherwise
// neighboring cells can meet at the same height with a visible color seam.
Mat valleyFloor(V2 p,const Mat& paving) {
    constexpr float pitch=CellSize/4;
    const V2 origin{std::floor(p.x/pitch)*pitch,std::floor(p.y/pitch)*pitch};
    const V2 t=(p-origin)/pitch;
    auto blend=[](Mat a,Mat b,float f) {
        a.color=mixColor(a.color,b.color,f);
        a.rough=lerp(a.rough,b.rough,f);
        return a;
    };
    auto row=[&](V2 a) {
        Mat left=valleySample(a,paving);
        return t.x==0 ? left : blend(left,valleySample(a+V2{pitch,0},paving),t.x);
    };
    Mat first=row(origin);
    return t.y==0 ? first : blend(first,row(origin+V2{0,pitch}),t.y);
}

// Use the same diagonal as groundQuad so roots track both triangles.
V3 groveRoot(V3 a,V3 b,V3 c,V3 d,float u,float v) {
    return a+(b-a)*u+(d-a)*v+(a+c-b-d)*std::min(u,v);
}

void grove(Geo g,const City& city,V3 a,V3 b,V3 c,V3 d,int detail,Rng& rng,int& spare) {
    float u=rng.range(.12f,.88f),v=rng.range(.12f,.88f);
    auto clear=[&](V3 p) {
        // Leave the view from the summit turnout down to Crown open.
        if (p.y>-1335 && std::abs(p.x+1280)<140) return false;
        if (p.z<8) {
            if (p.z!=Shelf) return false;
            float pocket=.48f+.27f*std::sin(p.x*.098f+p.y*.042f)+.24f*std::sin(p.y*.087f-p.x*.069f);
            if (pocket*woodland(p.xy())<.37f) return false;
        }
        return hasClearance(city,p.xy());
    };
    V3 p=groveRoot(a,b,c,d,u,v);
    if (!clear(p)) return;
    float h=rng.range(7,18);
    Rng sapling{rng.next()};
    if (detail<2 || h>(p.z==Shelf ? 15.f : 13.f)) fir(g,p,h,detail,rng);
    // Grow a second, shorter generation in pockets on the same ground patch.
    int cost=detail ? 5 : 14;
    if (detail==2 || spare<cost || sapling.value()>.76f) return;
    V3 q=groveRoot(a,b,c,d,1-u,1-v);
    if (len2(q.xy()-p.xy())<6 || !clear(q)) return;
    float lower=h*sapling.range(.44f,.83f);
    fir(g,q,lower,detail+1,sapling);
    spare-=cost;
}

// A block that joints have cut out of the rock and rain has worn round. Every joint is a plane around its middle, and a
// high power of all of them makes one closed surface, whose edges are as wide as the wear. The front stays behind y=0.
void outcrop(Geo g,float width,float depth,float height,Rng& source,int detail,float shelter) {
    Rng rng{source.next()};
    const RGB stone=mixColor(0x7d868c,0xb0a594,rng.value());
    const RGB moss=mixColor(stone,0x515f3b,rng.range(.40f,.85f));
    const V3 origin=g.frame.origin;
    V2 phase=V2{dot(origin.xy(),g.frame.x.xy()),origin.z}*.375f;
    phase-=V2{std::floor(phase.x),std::floor(phase.y)};
    // Follow the same wet runs as the cut behind the stone.
    const float seep=.5f+.5f*std::sin(origin.x*.24f+origin.y*.17f);
    const float toe=-.52f-.25f*height;
    const V3 half{width,depth,(height-toe)*.5f},middle{0,-depth,(height+toe)*.5f};
    // Bedding leans the same way through the whole stone. The other joints cut off corners at random.
    const float lean=rng.range(-.34f,.34f),dip=rng.range(-.10f,.30f);
    std::array<V3,14> cuts{V3{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    cuts[6]=unit(V3{lean,dip,1})/rng.range(.74f,.92f);
    cuts[7]=unit(V3{rng.range(-.25f,.25f),1,rng.range(.08f,.42f)})/rng.range(.66f,.90f);
    for (int i=8;i<int(cuts.size());++i) {
        const float turn=Tau*(float(i)+rng.range(-.35f,.35f))/float(cuts.size()-8);
        cuts[i]=unit(V3{dir(turn),rng.range(-.15f,1.1f)})/rng.range(.80f,1.08f);
    }
    const V3 grain{rng.range(0,9),rng.range(0,9),rng.range(0,9)};
    const float layers=rng.range(2.2f,3.6f);
    auto surface=[&](V3 way) {
        float sum=0;
        for (V3 cut:cuts) {
            float t=std::max(0.f,dot(way,cut));
            t*=t; t*=t; t*=t; t*=t;
            sum+=t*(detail ? 1 : t); // To the 32nd power up close and the 16th beyond.
        }
        V3 p=way*std::pow(sum,detail ? -1/16.f : -1/32.f);
        if (detail) return p;
        // Soft beds weather back between hard ones, and no face is flat.
        const float bed=(p.z-lean*p.x)*layers+grain.x,edge=bed-std::floor(bed);
        const float notch=smooth(0,.16f,edge)*smooth(1,.72f,edge);
        const float bumps=std::sin(p.x*3.1f+grain.x+1.7f*std::sin(p.z*2.3f+grain.y))*std::sin(p.y*2.7f+p.z*1.9f+grain.z);
        return p*(.93f+.045f*notch+.028f*bumps);
    };
    const int n=detail ? 2 : height<2 ? 4 : 6;
    const std::array<std::array<V3,3>,5> sides{{{V3{0,1,0},{-1,0,0},{0,0,1}},{V3{0,-1,0},{1,0,0},{0,0,1}},
                                               {V3{1,0,0},{0,1,0},{0,0,1}},{V3{-1,0,0},{0,-1,0},{0,0,1}},{V3{0,0,1},{1,0,0},{0,1,0}}}};
    for (const auto& [out,across,rise]:sides) {
        auto at=[&](float u,float v) {
            const V3 p=surface(unit(out+across*std::tan(u*Pi*.25f)+rise*std::tan(v*Pi*.25f)));
            return middle+V3{p.x*half.x,p.y*half.y,p.z*half.z};
        };
        const float wide=std::abs(dot(half,across)),tall=std::abs(dot(half,rise));
        const auto start=std::uint32_t(g.mesh.vertices.size());
        for (int j=0;j<=n;++j) for (int i=0;i<=n;++i) {
            const float u=2*float(i)/float(n)-1,v=2*float(j)/float(n)-1;
            constexpr float e=.06f;
            const V3 p=at(u,v),normal=unit(cross(at(u+e,v)-at(u-e,v),at(u,v+e)-at(u,v-e)),out);
            const float dry=smooth(-.36f,height*.6f,p.z),ledge=smooth(.62f,.95f,normal.z);
            const float wet=seep*sat(.5f+.3f*shelter+.2f*p.y/depth-.4f*dry);
            const RGB color=mixColor(stone,moss,ledge*(.26f+.50f*wet)+.20f*wet);
            const float light=(.50f+.58f*dry)*(1-.23f*wet);
            g.vertex(p,normal,phase+V2{std::tan(u*Pi*.25f)*wide,std::tan(v*Pi*.25f)*tall}*.375f,bedrock(tint(color,light),.36f+.15f*dry+.18f*ledge-.17f*wet));
        }
        for (int j=0;j<n;++j) for (int i=0;i<n;++i) {
            const auto a=start+std::uint32_t(j*(n+1)+i),b=a+std::uint32_t(n+1);
            g.face(a,a+1,b+1);
            g.face(a,b+1,b);
        }
    }
}

// Weatherproof isolator, rain hood, recessed vents and the drivers' white corner.
void passAccess(Geo g) {
    g.box({0,0,-.19f},{2.1f,1.31f,.8f},Caisson);
    g.box({0,0,.98f},{1.44f,.79f,1.57f},steel(0x435256,.48f));
    g.box({0,.07f,1.8f},{1.65f,1.08f,.095f},steel(0x96998a));
    g.box({-.28f,-.12f,2.43f},{.085f,.085f,1.21f},steel(0x59676a));
    g.box({-.28f,-.12f,2.93f},{.14f,.14f,.24f},{0xf2a249,.41f,.12f,.24f});
    auto paint=[&](float x,float z,float w,float h,Mat mat) {
        g.quad({x+w,.401f,z},{x,.401f,z},{x,.401f,z+h},{x+w,.401f,z+h},mat);
    };
    paint(-.02f,.24f,.032f,1.46f,0x1b2529);
    for (int i=0;i<5;++i) paint(.14f,.39f+i*.082f,.43f,.044f,0x192326);
    paint(-.58f,1.08f,.09f,.45f,0xe6dfc8);
    paint(-.49f,1.44f,.36f,.09f,0xe6dfc8);
    paint(.15f,1.37f,.41f,.16f,0xe6a342);
}

// Both sides are sampled in world space, including at the shared graph nodes.
// The left bank backs onto the ridge. Keep the harbor side below the rail.
std::array<V3,3> bankProfile(const City& city,const Road& road,float s,float side) {
    V3 p=road.at(s);
    V2 out=right(unit(road.tangent(s).xy()))*side;
    float wave=.5f+.3f*std::sin(p.x*.071f+p.y*.053f)+.2f*std::sin(p.y*.19f-p.x*.24f);
    float gap=smooth(12,28,p.z);
    if (side>0) {
        gap*=smooth(85,112,std::abs(p.x+1280)+std::abs(p.y+1330));
        // Lower the first bank section through each ramp landing. The same
        // profile keeps its spillway and loose rocks out of the crossing.
        if (city.nodes[road.a].signal) gap*=smooth(12,32,s);
        if (city.nodes[road.b].signal) gap*=smooth(12,32,road.length()-s);
    } else gap*=smooth(15,34,std::min(std::abs(p.x+1280),std::abs(p.x+1254))+std::abs(p.y+1330)); // The beacon and the garage.
    float crest=side<0 ? 1.3f+4.9f*wave : .72f+wave*.71f;
    float run=side<0 ? 8.2f+wave*4 : 6.2f+wave*2.1f;
    V2 back=p.xy()+out*(side<0 ? 17.f : 12.f);
    return {{p+V3{out*5.7f,-1.1f},p+V3{out*run,crest*gap-1},
             {back,std::min(p.z,terrainAt(back))-3.5f}}};
}

void bankFace(Geo g,const Road& road,float start,float step,float side,
              const std::array<V3,3>& a,const std::array<V3,3>& b) {
    if (a[1].z<a[0].z+.35f && b[1].z<b[0].z+.35f) return;
    if (g.mesh.layout) {
        const auto& l=side<0 ? b : a;
        const auto& r=side<0 ? a : b;
        for (int i : {0,1}) groundQuad(*g.mesh.layout,l[i],r[i],r[i+1],l[i+1]);
    }
    // Meet adjacent cuts at the same grain, slope and moisture, even when
    // the section on the other side of a cell boundary changes detail.
    auto strip=[&](const std::array<V3,3>& row,float station,float u) {
        V3 along=road.tangent(station);
        V3 face=unit(cross(along,row[1]-row[0])*side,Up);
        V3 back=unit(cross(along,row[2]-row[1])*side,Up);
        float damp=.5f+.5f*std::sin(row[1].x*.24f+row[1].y*.17f);
        RGB rock=mixColor(0xa39d8f,0x6d7274,damp);
        RGB moss=mixColor(rock,0x56643a,.78f);
        float v=len(row[1]-row[0])*Grain;
        auto first=g.vertex(row[0],face,{u,0},bedrock(tint(rock,.71f),.38f-.12f*damp));
        g.vertex(row[1],face,{u,v},bedrock(moss,.63f));
        g.vertex(row[1],back,{u,v},bedrock(moss,.63f));
        g.vertex(row[2],back,{u,v+len(row[2]-row[1])*Grain},bedrock(0x4e5c34,.7f));
        return first;
    };
    float u=start*Grain-std::floor(start*Grain);
    auto l=strip(a,start,u),r=strip(b,start+step,u+step*Grain);
    if (side<0) std::swap(l,r);
    for (int i : {0,2}) {
        g.face(l+i,r+i,r+i+1);
        g.face(l+i,r+i+1,l+i+1);
    }
    // A neighbor may already have switched to the distant terrain alone.
    auto cap=[&](V3 p,V3 q,V3 r) {
        V3 n=unit(cross(q-p,r-p));
        V2 axis=unit((q-p).xy());
        constexpr Mat end=bedrock(0x545f5c,.62f);
        auto base=g.vertex(p,n,{},end);
        for (V3 v : {q,r})
            g.vertex(v,n,V2{dot((v-p).xy(),axis),v.z-p.z}*Grain,end);
        g.face(base,base+1,base+2);
    };
    const auto& first=side<0 ? a : b;
    const auto& last=side<0 ? b : a;
    cap(first[0],first[2],first[1]);
    cap(last[0],last[1],last[2]);
}

void rockCourse(Geo g,const Road& road,float start,float end,float rise,int detail,Rng& rng) {
    // Step the battered concrete footing down at the ends of each rock cut.
    auto profile=[&](float s) {
        V3 p=road.at(s);
        V3 out{-right(unit(road.tangent(s).xy())),0};
        float top=rise>2.1f ? .86f : .48f;
        return std::array<V3,4>{p+out*5.46f-Up*.68f,p+out*5.6f+Up*top,
                                p+out*6.17f+Up*top,p+out*6.17f-Up*.68f};
    };
    if (!detail) {
        auto a=profile(start),b=profile(end);
        if (g.mesh.layout) {
            V3 u=(a[1]+a[2])*.5f,v=(b[1]+b[2])*.5f;
            retainingFace(g,{u.xy(),a[0].z},{v.xy(),b[0].z},v,u,len((a[2]-a[1]).xy()));
        }
        g.quad(b[0],a[0],a[1],b[1],{0x797971,.45f,0,0,Surface::Concrete},{5,.55f});
        g.quad(b[1],a[1],a[2],b[2],{0x959488,.31f,0,0,Surface::Concrete},{5,.19f});
        g.quad(b[2],a[2],a[3],b[3],Granite);
        g.quad(a[0],a[3],a[2],a[1],Granite);
        g.quad(b[0],b[1],b[2],b[3],Granite);
    }
    for (int i=0;i<3;++i) {
        float s=lerp(start,end,(i+rng.range(.3f,.7f))/3);
        V2 direction=unit(road.tangent(s).xy());
        float shelter=rng.value();
        V3 p=road.at(s)-V3{right(direction)*lerp(6.42f,6.94f,shelter),0};
        Geo ledge=g.local(p,heading(direction)+rng.range(-.2f,.2f));
        float width=rng.range(2.12f,3.56f),depth=rng.range(1.25f,2.68f);
        outcrop(ledge,width,depth,(.7f+rise*.54f)*rng.range(.59f,1.26f),rng,detail,shelter);
    }
}

void spillway(Geo g,const Road& road,float start,float end) {
    auto channel=[&](float s) {
        V3 p=road.at(s),out{right(unit(road.tangent(s).xy())),0};
        return std::array<V3,6>{p+out*4.42f-Up*.54f,p+out*4.54f-Up*.02f,
                                p+out*4.8f-Up*.17f,p+out*5.13f-Up*.17f,
                                p+out*5.36f-Up*.02f,p+out*5.54f-Up*.54f};
    };
    auto a=channel(start),b=channel(end);
    for (int j=0;j<5;++j) {
        Mat m=j==2 ? Mat{0x39464a,.14f,.23f} : Caisson;
        g.quad(a[j],b[j],b[j+1],a[j+1],m,{4,.15f});
    }
    g.tri(a[0],a[1],a[2],Granite);
    g.quad(a[0],a[2],a[3],a[5],Granite);
    g.tri(a[3],a[4],a[5],Granite);
    g.tri(b[2],b[1],b[0],Granite);
    g.quad(b[5],b[3],b[2],b[0],Granite);
    g.tri(b[5],b[4],b[3],Granite);
}

// Each section belongs to the road span containing its middle station. Use
// the same arc samples for both cells, even where the road tessellation changes.
template<class Draw>
void passSections(const City& city,const Cell& cell,Draw draw) {
    for (Span span : cell.spans) {
        const Road& road=city.roads[span.road];
        if (road.kind!=Street::Ridge || road.path[span.segment].z<10) continue;
        int count=std::max(1,int(road.length()/14.f));
        float step=road.length()/count;
        int i=int((road.arc[span.segment]+road.arc[span.segment+1])*.5f/step);
        float mid=(i+.5f)*step;
        if (mid<road.arc[span.segment] || mid>=road.arc[span.segment+1]) continue;
        draw(road,i,step,mixBits(unsigned(i)+unsigned(span.road)*0x31a79u));
    }
}

int retainingWalls(Geo out,const City& city,const Cell& cell,int detail,int budget) {
    // Pass trees and nearby saplings depend on the exact number of faces left.
    // During layout, build just the pass in a temporary mesh to share that count.
    Mesh pass;
    pass.layout=out.mesh.layout;
    Geo g=pass.layout ? Geo{pass} : out;
    // Draw all continuous surfaces first. Only discrete objects use the
    // remaining budget, so a long bend cannot truncate a wall at a tile edge.
    // Credit only the extra faces actually drawn on the pass. Per 14 m section
    // both banks add at most 48/12 (near/mid).
    auto first=g.mesh.indices.size();
    auto left=[&] { return budget-int((g.mesh.indices.size()-first)/3); };
    // A tree costs what its first version did, so that nothing beside the road moves when firs change.
    auto plant=[&](V3 foot,float h,int charge,Rng& rng,int layers,float drop=0) {
        const auto before=g.mesh.indices.size();
        fir(g,foot,h,detail,rng,layers,drop);
        budget+=int((g.mesh.indices.size()-before)/3)-charge;
    };
    if (detail<2) passSections(city,cell,[&](const Road& road,int i,float step,unsigned seed) {
        Rng rng{seed};
        for (float side : {-1.f,1.f}) {
            auto a=bankProfile(city,road,i*step,side),b=bankProfile(city,road,(i+1)*step,side);
            bankFace(g,road,i*step,step,side,a,b);
            float rise=(a[1].z+b[1].z-a[0].z-b[0].z)*.5f-1.1f;
            if (side<0 && rise>.3f) {
                // Keep the original 40-face near charge regardless of exposed beds.
                auto before=g.mesh.indices.size();
                rockCourse(g,road,i*step,(i+1)*step,rise,detail,rng);
                budget+=int((g.mesh.indices.size()-before)/3)-(detail ? 0 : 40);
            }
            if (!detail && side>0 && rise>-.35f)
                spillway(g,road,i*step,(i+1)*step);
        }
    });
    passSections(city,cell,[&](const Road& road,int i,float step,unsigned seed) {
        float mid=(i+.5f)*step;
        V3 p=road.at(mid);
        V2 direction=unit(road.tangent(mid).xy());
        Rng rng{seed^0x47dd37u};
        auto a=bankProfile(city,road,i*step,-1),b=bankProfile(city,road,(i+1)*step,-1);
        bool trees=a[1].z>a[0].z+1.85f && rng.value()<.84f;
        float height=rng.range(5.5f,15.5f);
        float lower=rng.range(4.2f,9.7f);
        if (detail==2) {
            float drop=a[1].z-a[0].z;
            if (trees && height>11 && left()>=5) plant(a[1],height,5,rng,7,drop);
            return;
        }
        if (const int charge=detail ? 5 : 34;trees && left()>=charge) plant(a[1],height,charge,rng,7);
        if (p.z<22) return;
        Geo shoulder=g.local(p,heading(direction));
        float rise=(a[1].z+b[1].z)*.5f-p.z;
        if (rise>.3f) {
            if (i%7==3) {
                if (!detail && left()>=78) passAccess(shoulder.local({0,-5.22f,0}));
            } else if (const int charge=detail ? 5 : 24;trees && left()>=charge) {
                plant(lerp(a[1],b[1],.32f)-Up*.8f,lower,charge,rng,5);
            }
        }
        auto c=bankProfile(city,road,i*step,1),d=bankProfile(city,road,(i+1)*step,1);
        if (!detail && !pass.layout) {
            // Grass and bushes on the crest of both banks and behind them.
            Rng wild{seed^0x9e21u};
            const auto before=g.mesh.indices.size();
            for (int k=0;k<16;++k) {
                const auto& u=k%2 ? c : a;
                const auto& v=k%2 ? d : b;
                const float t=wild.value(),back=wild.value();
                const bool bush=wild.index(5)==0;
                const float size=bush ? wild.range(.5f,1.1f) : wild.range(.28f,.62f);
                if (u[1].z<u[0].z+.35f || v[1].z<v[0].z+.35f) continue;
                clump(g,lerp(lerp(u[1],v[1],t),lerp(u[2],v[2],t),.03f+.8f*back*back),size,
                      bush ? Picture::Shrub+k%2 : Picture::Tuft,wild,0);
            }
            budget+=int((g.mesh.indices.size()-before)/3);
        }
        if (detail || left()<30) return;
        if (c[1].z>c[0].z+.46f && d[1].z>d[0].z+.46f) {
            for (int j=-1;j<=1;++j) {
                if (j && rng.value()<.23f) continue;
                float along=j*3.7f+rng.range(-.66f,.66f);
                float s=mid+along;
                V2 tangent=unit(road.tangent(s).xy());
                V3 foot=road.at(s)+V3{right(tangent)*rng.range(5.98f,7.35f),0};
                Geo rock=g.local(foot,heading(tangent)+Pi+rng.range(-.32f,.32f));
                float width=rng.range(.53f,1.66f),depth=width*rng.range(.54f,.9f);
                const auto before=g.mesh.indices.size();
                outcrop(rock,width,depth,std::min(.66f,width*rng.range(.27f,.62f)),rng,detail);
                budget+=int((g.mesh.indices.size()-before)/3)-10; // Charge the same ten faces per loose stone to preserve placements.
            }
        }
    });
    return left();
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

// Two independent rows of ground at each mouth leave a vertical face with an
// opening for the lining. A wall of cast concrete holds the hill back there. A continuous height field here would seal the bore.
void portalFace(Geo g,V3 lowA,V3 lowB,V3 highA,V3 highB,V3 end,float width,bool west) {
    constexpr Mat wall=laid(Cover::Cast,0xa6a49c,.74f),trim=laid(Cover::Cast,0xb9b7ae,.7f);
    auto piece=[&](V3 a,V3 b,V3 c,V3 d) {
        if (g.mesh.layout) {
            retainingFace(g,a,b,c,d,.12f);
            return;
        }
        if (west) {
            std::swap(a,b);
            std::swap(c,d);
        }
        if (std::max(d.z-a.z,c.z-b.z)<=0) return;
        // Rain washes dark tongues down from the coping.
        const int strips=std::max(1,int(std::ceil(std::abs(b.y-a.y)*2)));
        const auto first=std::uint32_t(g.mesh.vertices.size());
        for (int i=0;i<=strips;++i) {
            const float t=float(i)/float(strips);
            const V3 foot=lerp(a,b,t),top=lerp(d,c,t);
            const float damp=smooth(.45f,.75f,patchy({top.y,0},1.3f)),run=std::min(2+8*patchy({top.y,99},2.1f),.8f*(top.z-foot.z));
            const auto put=[&](V3 p,float shade) {
                Mat m=wall;
                m.color=tint(m.color,1-shade*damp);
                g.vertex(p,{west ? -1.f : 1.f,0,0},V2{p.y-end.y,p.z-end.z}*Grain,m);
            };
            put(foot,0);
            put(top-Up*run,.3f);
            put(top,.45f);
        }
        for (int i=0;i<strips;++i) for (unsigned row:{0u,1u}) {
            const auto k=first+3u*unsigned(i)+row;
            g.face(k,k+3,k+4);
            g.face(k,k+4,k+1);
        }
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
    if (g.mesh.layout || std::max(highA.z-lowA.z,highB.z-lowB.z)<.5f) return;
    // A rib on every joint of the wall, and a coping that the rain drips from.
    const V3 out{west ? -.12f : .12f,0,0};
    const float foot=std::abs(lowA.y-end.y)<width ? end.z+8.6f : lowA.z; // Above the sign.
    if (highA.z-foot>.5f) g.beam({(lowA+out).xy(),foot},highA+out,.7f,.24f,trim);
    g.beam(highA+out+Up*.12f,highB+out+Up*.12f,.7f,.5f,trim);
}

// Shallow runnels on the exposed fill. The top of the bench, level lots,
// tunnel lining and the low approaches keep the authored terrain height.
float erosion(const City& city,V2 p,float z) {
    if (z<26 || std::abs(p.y+1450)<85) return 0;
    float fold=std::sin(p.x*.112f+p.y*.089f+1.72f*std::sin(p.y*.047f));
    if (fold<.28f || !hasClearance(city,p)) return 0;
    float groove=smooth(.28f,.98f,fold)*smooth(26,65,z);
    return groove*(1.36f+.75f*std::sin(p.x*.061f-p.y*.134f));
}

Mat hillside(V3 p,V3 normal) {
    float rise=smooth(6,19,p.z);
    float rock=smooth(.98f,.67f,normal.z);
    float seep=.5f+.27f*std::sin(p.x*.18f+p.y*.27f)+.23f*std::sin(p.y*.08f-p.x*.13f);
    RGB moss=mixColor(mixColor(0x42542e,0x62693a,seep),0x76744a,.6f*patchy(p.xy(),37));
    RGB shale=mixColor(0x5f6467,0x918b7c,seep);
    const Mat soil=openGround(p.xy());
    RGB color=mixColor(soil.color,mixColor(moss,shale,rock),rise);
    return bedrock(color,lerp(soil.rough,.4f+.32f*seep-.12f*rock,rise));
}

constexpr float WalkRise=.26f;
constexpr float PavingStep=8.f;
constexpr int PavingSteps=int(CellSize/PavingStep);

} // namespace

bool gradedDistrict(const Cell& cell) {
    const V2 center=cellCenter(cell.x,cell.y);
    return std::abs(center.x)>=896 && std::abs(center.x)<2176 && center.y>=128 && center.y<1024;
}

namespace {

// Collapse only along level runs shared by both adjoining strips. Keep every
// edge sample, the shoulder normals and the 32 m valley color samples.
template<class Height,class Corner>
void distantPaving(Geo g,Height height,Corner corner,bool district,const Cell* walks=nullptr) {
    constexpr int N=PavingSteps;
    bool left[N+1][N+1]{};
    // Keep the full one-ring at a change of finish. A collapsed fan must
    // never reach across the toe, even on a perfectly level stretch.
    bool raised[N+1][N+1]{};
    if (walks) {
        for (int j=0;j<=N;++j)
            for (int i=0;i<=N;++i)
                raised[j][i]=walks->onPromenade({walks->x*CellSize+i*PavingStep,walks->y*CellSize+j*PavingStep});
    }
    auto level=[&](int j,int i,int dy,int dx) {
        if (walks) {
            for (int y=j-1;y<=j+1;++y)
                for (int x=i-1;x<=i+1;++x)
                    if (raised[y][x]!=raised[j][i]) return false;
        }
        // The extra ring contributes to the normals on the strip edges.
        for (int k : {0,-1,1,-2,2}) {
            const int y=j+k*dx,x=i+k*dy;
            const float z=height(y,x);
            if (!district && z!=Shelf) return false;
            for (int t : {-1,1,-2,2})
                if (height(y+t*dy,x+t*dx)!=z) return false;
        }
        return true;
    };
    for (int j=1;j<N;++j)
        for (int i=1;i<N;++i)
            left[j][i]=(district || i%4) && level(j,i,0,1);

    // Where the grade runs across the tile, merge vertically instead.
    // Never pull the same triangle in two different directions.
    auto above=[&](int j,int i) {
        if (!district || j==0 || j==N || i==0 || i==N) return false;
        for (int y=j-1;y<=j+1;++y)
            for (int x=i-1;x<=i+1;++x)
                if (left[y][x]) return false;
        return level(j,i,1,0);
    };
    std::uint32_t ids[N+1][N+1]{};
    auto point=[&](int j,int i,bool rock) {
        if (rock) return corner(j,i,true);
        auto& id=ids[j][i];
        if (!id) id=corner(j,i,false)+1;
        return id-1;
    };
    for (int j=0;j<=N;++j) {
        for (int i=0;i<=N;++i) {
            if (left[j][i]) ids[j][i]=point(j,i-1,false)+1;
            else if (above(j,i)) ids[j][i]=point(j-1,i,false)+1;
            if (!j || !i) continue;
            for (bool lower : {false,true}) {
                const bool rock=!district && (height(j-1,i-1)>Shelf || height(j,i)>Shelf ||
                                               (lower ? height(j,i-1) : height(j-1,i))>Shelf);
                const auto a=point(j-1,i-1,rock),c=point(j,i,rock);
                const auto b=lower ? point(j,i-1,rock) : point(j-1,i,rock);
                if (a==b || b==c) continue;
                if (lower) g.face(a,c,b);
                else g.face(a,b,c);
            }
        }
    }
}

void districtPaving(Geo g,V2 lo,int detail,const Cell* walks=nullptr) {
    // Include one sample beyond each edge for matching normals across tiles.
    constexpr int N=PavingSteps;
    V3 grid[N+3][N+3];
    for (int j=0;j<=N+2;++j) {
        for (int i=0;i<=N+2;++i) {
            V2 p=lo+V2{(i-1)*PavingStep,(j-1)*PavingStep};
            grid[j][i]={p,Shelf+districtRise(p)};
        }
    }
    if (Cell* layout=g.mesh.layout) {
        // Row-major pairs let landHeight go straight to the wheel's square.
        layout->ground.reserve(2*N*N);
        for (int j=1;j<=N;++j)
            for (int i=1;i<=N;++i)
                groundQuad(*layout,grid[j][i],grid[j][i+1],grid[j+1][i+1],grid[j+1][i]);
        return;
    }
    const Mat paving=forecourt(lo+V2{CellSize,CellSize}*.5f);
    auto corner=[&](int j,int i) {
        const V3 p=grid[j][i];
        const V3 dx=grid[j][i+1]-grid[j][i-1],dy=grid[j+1][i]-grid[j-1][i];
        return g.vertex(p,cross(dx,dy),p.xy()*pavingGrain(paving),paving);
    };
    if (detail==2) {
        distantPaving(g,[&](int j,int i) { return grid[j+1][i+1].z; },
                      [&](int j,int i,bool) { return corner(j+1,i+1); },true,walks);
        return;
    }
    for (int j=1;j<=N+1;++j) {
        for (int i=1;i<=N+1;++i) {
            const auto c=corner(j,i);
            if (j==1 || i==1) continue;
            g.face(c-N-2,c-N-1,c);
            g.face(c-N-2,c,c-1);
        }
    }
}

// Keep intersections in double through all three cuts. Rounding a long
// silhouette edge twice can move a shared grid corner by several ULPs.
void clipWalk(std::vector<std::pair<double,double>>& polygon,
              std::vector<std::pair<double,double>>& scratch,V2 a,V2 b,V2 c) {
    auto clip=[&](V2 origin,V2 end) {
        if (polygon.size()<3) return;
        scratch.clear();
        const V2 edge=end-origin;
        auto side=[&](auto p) { return edge.x*(p.second-origin.y)-edge.y*(p.first-origin.x); };
        auto p=polygon.back();
        double u=side(p);
        for (auto q:polygon) {
            const double v=side(q);
            if (u*v<0) {
                const double t=u/(u-v);
                scratch.emplace_back(p.first+t*(q.first-p.first),p.second+t*(q.second-p.second));
            }
            if (v>=0) scratch.push_back(q);
            p=q;
            u=v;
        }
        polygon.swap(scratch);
    };
    clip(a,b);
    clip(b,c);
    clip(c,a);
}

void gradedPaving(Geo g,const Cell& cell,V2 lo,int detail,V2 phase,std::span<const std::vector<V2>> blocks) {
    Mesh ground;
    districtPaving({ground},lo,detail,&cell);
    const Mat flags=forecourt(cellCenter(cell.x,cell.y),true);
    std::vector<std::uint32_t> base(ground.vertices.size());
    auto original=[&](std::uint32_t i) {
        if (!base[i]) {
            g.mesh.vertices.push_back(ground.vertices[i]);
            base[i]=std::uint32_t(g.mesh.vertices.size());
        }
        return base[i]-1;
    };
    // A triangle whose corners all belong to one convex piece needs no
    // clipping. Share its lifted corners with the cut faces along the rim.
    std::vector<size_t> owner(ground.vertices.size());
    std::vector<std::uint32_t> raised(ground.vertices.size());
    for (size_t i=0;i<ground.vertices.size();++i) {
        const V2 p=ground.vertices[i].p.xy();
        for (size_t j=0;j<blocks.size();++j) {
            V2 a=blocks[j].back();
            bool inside=true;
            for (V2 b:blocks[j]) {
                if (cross(b-a,p-a)<0) { inside=false; break; }
                a=b;
            }
            if (inside) { owner[i]=j+1; break; }
        }
    }
    auto lift=[&](std::uint32_t i) {
        if (!raised[i]) {
            const Vertex& v=ground.vertices[i];
            raised[i]=g.vertex(v.p+Up*WalkRise,v.n,v.p.xy()/2.4f-phase,flags)+1;
        }
        return raised[i]-1;
    };
    std::map<std::pair<float,float>,std::uint32_t> lifted;
    std::vector<std::pair<double,double>> cut,scratch;
    auto point=[&](size_t i) { return V2{float(cut[i].first),float(cut[i].second)}; };
    for (size_t i=0;i<ground.indices.size();i+=3) {
        const auto ia=ground.indices[i],ib=ground.indices[i+1],ic=ground.indices[i+2];
        const Vertex& a=ground.vertices[ia];
        const Vertex& b=ground.vertices[ib];
        const Vertex& c=ground.vertices[ic];
        const V3 ab=b.p-a.p,ac=c.p-a.p;
        const float area=cross(ab.xy(),ac.xy());
        if (area<=0) continue;
        if (owner[ia] && owner[ia]==owner[ib] && owner[ia]==owner[ic]) {
            const auto x=lift(ia),y=lift(ib),z=lift(ic);
            g.face(x,y,z);
            continue;
        }
        auto vertex=[&](V2 p) {
            if (!len2(p-a.p.xy())) return lift(ia);
            if (!len2(p-b.p.xy())) return lift(ib);
            if (!len2(p-c.p.xy())) return lift(ic);
            auto [entry,added]=lifted.try_emplace({p.x,p.y},0);
            if (added) {
                const V2 delta=p-a.p.xy();
                const float u=cross(delta,ac.xy())/area,v=cross(ab.xy(),delta)/area;
                const V3 q{p,a.p.z+u*ab.z+v*ac.z+WalkRise};
                const V3 n=a.n+(b.n-a.n)*u+(c.n-a.n)*v;
                entry->second=g.vertex(q,n,p/2.4f-phase,flags);
            }
            return entry->second;
        };
        double covered=0;
        for (const auto& block:blocks) {
            cut.clear();
            for (V2 p:block) cut.emplace_back(p.x,p.y);
            clipWalk(cut,scratch,a.p.xy(),b.p.xy(),c.p.xy());
            for (size_t j=2;j<cut.size();++j) {
                const float part=cross(point(j-1)-point(0),point(j)-point(0));
                if (part<=0) continue;
                covered+=part;
                const auto x=vertex(point(0)),y=vertex(point(j-1)),z=vertex(point(j));
                g.face(x,y,z);
            }
        }
        // The shelf continues under the apron at partial boundary faces.
        if (covered<area) {
            const auto x=original(ia),y=original(ib),z=original(ic);
            g.face(x,y,z);
        }
    }
}

void levelWalk(Geo g,V2 phase,V2 a,V2 b,V2 c) {
    const auto first=std::uint32_t(g.mesh.vertices.size());
    const Mat flags=forecourt((a+b+c)/3,true);
    for (V2 p:{a,b,c}) g.vertex({p,6.f},Up,p/2.4f-phase,flags);
    g.face(first,first+1,first+2);
}

void districtSurface(Geo g,const Cell& cell,V2 lo,int detail,V2 phase) {
    // Rejoin adjacent fan triangles while the outline stays convex. Clipping
    // their internal spokes separately would split every grid row many times.
    std::vector<std::vector<V2>> blocks;
    for (const auto& [a,b,c]:cell.promenades) {
        if (!blocks.empty()) {
            auto& p=blocks.back();
            const V2 last=p.back();
            if (len2(a.xy()-p.front())==0 && len2(b.xy()-last)==0 &&
                cross(last-p[p.size()-2],c.xy()-last)>=0 && cross(p[1]-p.front(),c.xy()-p.front())>=0) {
                p.push_back(c.xy());
                continue;
            }
        }
        blocks.push_back({a.xy(),b.xy(),c.xy()});
    }

    // Level blocks can share a cell with a hillside. Preserve their
    // original fans if the entire footprint still rests on the shelf.
    auto sloped=[&](const std::vector<V2>& block) {
        V2 low=block.front(),high=low;
        for (V2 p:block) {
            low={std::min(low.x,p.x),std::min(low.y,p.y)};
            high={std::max(high.x,p.x),std::max(high.y,p.y)};
        }
        for (const auto& [a,b,c]:cell.ground) {
            if (a.z==Shelf && b.z==Shelf && c.z==Shelf) continue;
            if (std::max({a.x,b.x,c.x})>=low.x && std::min({a.x,b.x,c.x})<=high.x &&
                std::max({a.y,b.y,c.y})>=low.y && std::min({a.y,b.y,c.y})<=high.y) return true;
        }
        return false;
    };
    const auto flat=std::stable_partition(blocks.begin(),blocks.end(),sloped);
    if (flat==blocks.begin()) districtPaving(g,lo,detail);
    else gradedPaving(g,cell,lo,detail,phase,{blocks.begin(),flat});
    for (auto it=flat;it!=blocks.end();++it) {
        const auto& p=*it;
        for (size_t i=2;i<p.size();++i) levelWalk(g,phase,p[0],p[i-1],p[i]);
    }
}

void upland(Geo g,const City& city,const Cell& cell,V2 lo,V2 hi,int detail,int spare) {
    constexpr int N=PavingSteps;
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
    float ground[N+1][N+2];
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
            ground[j][i]=z;
            grid[j][i]={p,z-erosion(city,p,z)};
            if (z!=Shelf) flat=false;
        }
    }
    const int stride=flat && seam<0 ? 4 : 1;
    const Mat paving=forecourt((lo+hi)*.5f);
    if (flat && woodland(lo)==0 && woodland({hi.x,lo.y})==0) {
        if (!g.mesh.layout) rectangle(g,lo,hi,Shelf,paving);
        return;
    }
    if (!flat && g.mesh.layout) g.mesh.layout->ground.reserve(g.mesh.layout->ground.size()+2*N*N);

    auto sample=[&](V2 p) {
        float z=terrainAt(p)-.26f;
        return V3{p,z-erosion(city,p,z)};
    };
    // Share grid vertices except where the rock meets a paved lot.
    std::uint32_t ids[N+1][N+2][2]{};
    // Under the firs lies earth instead of paving. A triangle has one surface, so this counts for the whole cell.
    const bool earth=woodland((lo+hi)*.5f)>.5f;
    auto corner=[&](int j,int i,bool rock) {
        auto& id=ids[j][i][rock];
        if (!id) {
            V3 p=grid[j][i];
            // Sample through the next cell for a common slope at both edges.
            // Keep the discontinuous tunnel lip one-sided.
            V3 east=i==last ? sample(p.xy()+V2{Step,0}) : grid[j][i+1];
            V3 westward=i==0 ? sample(p.xy()-V2{Step,0}) : grid[j][i-1];
            V3 dx=(i==seam ? p : east)-(seam>=0 && i==seam+1 ? p : westward);
            V3 dy=(j==N ? sample(p.xy()+V2{0,Step}) : grid[j+1][i])
                 -(j==0 ? sample(p.xy()-V2{0,Step}) : grid[j-1][i]);
            V3 normal=unit(cross(dx,dy),Up);
            // Fifty repeats per cell keep the sloping ground in phase across tiles.
            V2 uv=(p.xy()-lo)*(rock ? 50/CellSize : .25f);
            Mat floor=rock ? hillside(p,normal) : earth ? valleySample(p.xy(),paving) : valleyFloor(p.xy(),paving);
            if (earth) floor=bedrock(floor.color,floor.rough);
            id=g.vertex(p,normal,uv,floor)+1;
        }
        return id-1;
    };
    if (detail==2 && !g.mesh.layout && !flat && seam<0) {
        auto height=[&](int j,int i) {
            if (j>=0 && j<=N && i>=0 && i<=N) return grid[j][i].z;
            // Outside the grid only a level shelf can qualify. Erosion
            // starts well above it, so a terrain sample suffices here.
            const int y=std::clamp(j,0,N),x=std::clamp(i,0,N);
            return terrainAt(grid[y][x].xy()+V2{(i-x)*Step,(j-y)*Step})-.26f;
        };
        distantPaving(g,height,corner,false);
    } else for (int j=stride;j<=N;j+=stride) {
        for (int i=stride;i<=last;i+=stride) {
            V3 a=grid[j-stride][i-stride],b=grid[j-stride][i],p=grid[j][i],d=grid[j][i-stride];
            if (i-1==seam) {
                if (west) portalFace(g,a,d,b,p,end,bore->halfWidth+1,true);
                else portalFace(g,b,p,a,d,end,bore->halfWidth+1,false);
                continue;
            }
            if (g.mesh.layout) {
                if (a.z!=Shelf || b.z!=Shelf || p.z!=Shelf || d.z!=Shelf)
                    groundQuad(*g.mesh.layout,a,b,p,d);
                continue;
            }
            for (bool lower : {false,true}) {
                // Soil among the trees too, not green paving.
                bool rock=a.z>Shelf || p.z>Shelf || (lower ? d.z : b.z)>Shelf || woodland((a.xy()+p.xy())*.5f)>.5f;
                auto tl=corner(j-stride,i-stride,rock),br=corner(j,i,rock);
                if (lower) g.face(tl,br,corner(j,i-stride,rock));
                else g.face(tl,corner(j-stride,i,rock),br);
            }
        }
    }
    Rng seed{mixBits(cellKey(cell.x,cell.y)^0x97b31u)};
    for (int j=1;j<=N;++j) {
        for (int i=1;i<=last;++i) {
            if (i-1==seam) continue;
            V3 a=grid[j-1][i-1],b=grid[j-1][i],p=grid[j][i],d=grid[j][i-1];
            Rng rng{seed.next()};
            if (rng.value()<.17f && std::abs(ground[j-1][i]-ground[j][i-1])<=11)
                grove(g,city,a,b,p,d,detail,rng,spare);
            // Undergrowth stands in patches. From afar only its bushes are left.
            if (detail==2 || g.mesh.layout || !(earth || std::min({a.z,b.z,p.z,d.z})>Shelf)) continue;
            Rng wild{rng.next()};
            const float thick=patchy(a.xy(),29);
            if (thick<.30f) continue;
            const bool open=hasClearance(city,lerp(a,p,.5f).xy());
            for (int k=0;k<(detail ? 4 : 5);++k) {
                const V3 foot=groveRoot(a,b,p,d,wild.value(),wild.value());
                const bool bush=wild.value()<.7f*(thick-.42f);
                const float size=bush ? wild.range(.5f,1.3f) : wild.range(.3f,.7f);
                if (open && !bush && k%2) continue; // Grass counts beside the road.
                if ((bush || !detail) && (open || hasClearance(city,foot.xy(),true)))
                    clump(g,foot,size,bush ? Picture::Shrub+k%2 : Picture::Tuft,wild,open || detail);
            }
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
        }
        if (detail==2) continue;
        for (float x : {-15.f,-7.f,7.f,15.f}) {
            pier.tube({x,-32,Foot},{x,-32,1.8f},.35f,steel(),6);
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
    }
}

void garageBase(Geo g,int detail) {
    // Continue the launch apron under the camera, behind the first road row.
    auto slab=[&](V3 center,V3 size,Mat material) {
        if (g.mesh.layout) {
            V2 half=size.xy()*.5f;
            rectangle(g,center.xy()-half,center.xy()+half,center.z+size.z*.5f,material);
        } else g.box(center,size,material);
    };
    slab({-9,0,-.18f},{18,9,.34f},Caisson);
    for (float side : {-1.f,1.f}) {
        slab({-8,side*4.35f,.085f},{20,.36f,.2f},steel(0x454d52));
        if (detail==2 || g.mesh.layout) continue;
        g.box({-9,side*3.63f,-.005f},{17.85f,.12f,.012f},{0xd5c388});
        for (int i=0;i<6;++i)
            g.box({-1.5f-i*3,side*4.35f,.189f},{1.6f,.34f,.012f},{0xeeb455});
    }
    if (!detail && !g.mesh.layout) {
        g.box({-.52f,0,-.006f},{.38f,8.25f,.012f},steel(0x30383d));
        for (int i=-22;i<=22;++i)
            g.box({-.52f,i*.18f,.003f},{.34f,.045f,.01f},steel(0x788086));
    }
}

// Linear interpolation leaves a hard break at the crest of each fold.
float relief(float station,float scale) {
    float x=station/scale;
    int i=int(std::floor(x));
    auto value=[](int k) {
        return float(mixBits(std::uint32_t(k))>>8)*(1.f/8388608.f)-1;
    };
    return lerp(value(i),value(i+1),x-i);
}

// Station zero is the middle of the north edge. Walk from the east
// cape to the west, fanning out around both corners.
constexpr float HillStep=16,SideOrigin=CityEast-MapLow.y;
constexpr float CapeStation=SideOrigin+CityEdge;
constexpr float OuterRun=2450,OuterVariation=120;

std::pair<V2,V2> highlandRay(float s) {
    float side=std::abs(s)-CityEast;
    V2 edge{clamp(-s,MapLow.x,CityEast),MapLow.y+std::max(0.f,side)};
    V2 out{std::copysign(smooth(-640,0,side),-s),-smooth(640,0,side)};
    return {edge,out};
}

// Keep the shelf level through the last cells used by landHeight.
auto highlandProfile(float s) {
    const auto [edge,out]=highlandRay(s);
    float cape=smooth(CityEdge,CityEdge-530,edge.y);
    float uplands=smooth(-420,-2050,edge.y);

    // Dissect the front range with branching gullies. Carry the same
    // fracture up through the ledges, narrowing it at the exposed lip.
    float fold=relief(s+7130,324);
    float rib=relief(s+387,96);
    float split=relief(s+1980,37);
    float shale=relief(s-780,16);
    float gully=1-std::abs(relief(s+32*fold,76));
    float cut=gully*gully*gully;
    float spur=34*fold+26*rib+12*split-14*cut;
    float front=142+32*uplands+spur+43*relief(s+9100,581)+8*shale;
    float bench=front*(.46f+.10f*relief(s+74,174)-.08f*cut);
    float scarp=384-spur+28*relief(s-57,133);
    float lip=scarp+12+17*(1-rib)+9*cut;

    // A second watershed has its own drainage and a higher, broken
    // skyline. Let the more distant divide show through its low passes.
    float divide=s+11370+48*fold;
    float buttress=relief(divide,142)+.45f*relief(divide,52);
    float peak=226+65*uplands+70*relief(divide,453)+53*buttress
              +15*relief(divide,23)-38*std::abs(relief(divide,95));
    float distant=248+123*uplands+93*relief(s+5900,605)+48*relief(s-530,178)
                 +31*relief(s-1240,61)+12*relief(s-345,24);
    auto point=[&](float run,float rise) { return V3{edge+out*run,Shelf+cape*rise}; };
    return std::array<V3,14>{{
        point(0,0),point(153+20*fold,0),
        point(207+20*rib,26+12*fold+9*relief(s+100,51)),
        point(scarp-48,bench*(.76f+.17f*split)),
        point(scarp,bench),point(lip,front*(.79f+.065f*split)),
        point(lip+18+7*shale,front*(.83f+.065f*split)),
        point(lip+60-19*split,front),
        point(629+59*fold,61+27*rib),
        point(790-45*buttress,peak*(.58f+.08f*fold)),
        point(927-59*buttress,peak),point(1130+41*rib,114+31*fold),
        point(1560+84*fold,distant),
        V3{edge+out*(OuterRun+OuterVariation*fold),-3} // The far side runs into the sea.
    }};
}

// The lines above are a hundred meters apart. Between them water has cut ribs and gullies that run downhill.
constexpr int HillSpans[]{1,3,6,2,2,1,2,6,6,5,5,9,5};
constexpr int HillRows=std::accumulate(std::begin(HillSpans),std::end(HillSpans),1);

std::array<V3,HillRows> hillRows(float s) {
    const auto bones=highlandProfile(s);
    const int last=int(bones.size())-1;
    std::array<V3,HillRows> rows;
    int n=0;
    for (int j=0;j<last;++j) for (int i=0;i<HillSpans[j];++i) {
        const float t=float(i)/float(HillSpans[j]);
        const V3 a=bones[std::max(0,j-1)],b=bones[j],c=bones[j+1],d=bones[std::min(last,j+2)];
        V3 p=(b*2+(c-a)*t+(a*2-b*5+c*4-d)*(t*t)+(b*3-a-c*3+d)*(t*t*t))*.5f;
        const float run=len((p-bones[0]).xy()),height=j ? std::max(0.f,p.z-Shelf) : 0;
        const V2 warped{s+38*patchy({s,run},210),run*.42f};
        float rib=0,weight=1,strength=.5f,scale=148;
        for (int octave=0;octave<3;++octave) {
            float edge=1-std::abs(2*patchy(warped+V2{977.f*float(octave),311},scale)-1);
            edge*=edge*weight;
            weight=sat(1.7f*edge);
            rib+=edge*strength;
            strength*=.52f;
            scale*=.44f;
        }
        p.z=(j ? std::max(Shelf,p.z) : Shelf)+(rib-.30f)*std::min(height*.62f,64.f);
        rows[n++]=p;
    }
    rows[n]=bones[last];
    return rows;
}

inline void sampleGround(V2 point,const V3& a,const V3& b,const V3& c,float& height,V2* slope=nullptr) {
    if (point.y<std::min({a.y,b.y,c.y}) || point.y>std::max({a.y,b.y,c.y}) ||
        point.x<std::min({a.x,b.x,c.x}) || point.x>std::max({a.x,b.x,c.x})) return;
    V3 ab=b-a,ac=c-a;
    V3 n=cross(ab,ac);
    if (std::abs(n.z)<1.e-6f) return;
    V2 delta=point-a.xy();
    float u=cross(delta,ac.xy())/n.z,v=cross(ab.xy(),delta)/n.z;
    if (u<-.00001f || v<-.00001f || u+v>1.00001f) return;
    // Take the exposed surface where a rock bank or slab overlaps
    // the base. Never average across a portal or probe its far side.
    float z=a.z+u*ab.z+v*ac.z;
    if (z<=height) return;
    height=z;
    if (slope) {
        // Limit the attitude on near-vertical rock, never its height.
        V2 grade=-n.xy()/n.z;
        *slope=len2(grade)>1 ? unit(grade) : grade;
    }
}

float headlandHeight(V2 point) {
    // The side cells count from the cape, leaving a short step at each north corner.
    constexpr int corner=int(CityEast/HillStep);
    const int last=corner+int(std::ceil((CityEdge-MapLow.y)/HillStep));
    const auto station=[&](int i) {
        const int k=std::abs(i);
        const float s=k<=corner ? k*HillStep : CapeStation-(last-k)*HillStep;
        return i<0 ? -s : s;
    };
    const auto side=[&](int i) {
        const auto [edge,out]=highlandRay(station(i));
        return cross(out,point-edge);
    };
    // Rays sweep monotonically around each half of the coast.
    int lo=point.x>0 ? -last : 0,hi=lo+last;
    while (hi-lo>1) {
        const int mid=lo+(hi-lo)/2;
        if (side(mid)<0) lo=mid;
        else hi=mid;
    }
    // Also test the adjoining strip within rounding distance of a shared ray.
    if (lo>-last && side(lo)>-.01f) --lo;
    if (hi<last && side(hi)<.01f) ++hi;

    // Keep the three rows meeting a probe near a seam, keyed from one.
    const auto row=[&](int i) -> const std::array<V3,HillRows>& {
        static thread_local std::array<V3,HillRows> rows[3];
        static thread_local int keys[3]{};
        const int key=i+last+1,slot=key%3;
        if (keys[slot]!=key) {
            rows[slot]=hillRows(station(i));
            keys[slot]=key;
        }
        return rows[slot];
    };
    float height=0;
    for (int i=lo;i<hi;++i) {
        const auto& a=row(i);
        const auto& b=row(i+1);
        for (int j=1;j<HillRows;++j) {
            sampleGround(point,a[j-1],b[j-1],b[j],height);
            sampleGround(point,a[j-1],b[j],a[j],height);
        }
    }
    return height;
}

// How densely firs stand, from 0 to 1. They need soil under them and stop below the bare tops.
float forest(V3 p,float level) {
    const float height=p.z-Shelf,line=150+110*patchy(p.xy(),330);
    return smooth(.55f,.74f,level)*smooth(line+26,line-30,height)*smooth(5,15,height)
          *smooth(.30f,.52f,.62f*patchy(p.xy(),190)+.38f*patchy(p.xy()+V2{51,83},47));
}

Mat hillCover(V3 p,V3 n,float run) {
    const float broad=patchy(p.xy()+V2{313,71},120),fine=patchy(p.xy(),29);
    const float ledge=.5f+.5f*std::sin(p.z*.31f+5*broad+2*fine);
    RGB stone=tint(mixColor(0x90887a,0x5d656c,broad),.80f+.30f*ledge);
    const RGB grass=mixColor(0x4c5a33,0x7a7650,.35f*broad+.65f*fine);
    RGB tone=mixColor(stone,grass,smooth(.60f,.82f,n.z+.12f*(fine-.5f)));
    tone=mixColor(tone,0x26342a,.90f*forest(p,n.z));
    // Air between the ranges. The fog of the scene adds its own.
    return bedrock(mixColor(tone,0x61738b,.42f*smooth(620,1700,run)),.90f-.18f*smooth(.8f,.5f,n.z));
}

// Firs on a slope of the far hills. Each keeps its place at every distance.
void hillWood(Geo g,V3 a,V3 b,V3 c,V3 d,float run,unsigned seed,int detail) {
    const V3 slope=cross(b-a,d-a),middle=(a+b+c+d)*.25f;
    const float cover=forest(middle,std::abs(unit(slope).z)),stand=run>640 ? 1.45f : 1;
    if (cover<.12f) return;
    Rng rng{mixBits(seed)};
    const int count=int(len(slope)*cover/(150*stand*stand)+rng.value());
    const V3 across{unit((b-a).xy()),0};
    for (int i=0;i<count;++i) {
        Rng tree{rng.next()};
        const V3 root=groveRoot(a,b,c,d,tree.value(),tree.value());
        const float h=tree.range(9,19)*stand*(.72f+.28f*cover);
        if (detail<2) {
            fir(g,root,h,1,tree);
            continue;
        }
        const RGB needles=mixColor(0x8fa396,0xdfe6c4,tree.value());
        plantSheet(g,root-Up*(.06f*h),root+Up*h,across*(h*tree.range(.33f,.42f)),Picture::Spruce+tree.index(2),
                 mixColor(needles,0x8f9db0,.42f*smooth(620,1700,run)));
    }
}

void headlands(Geo g,V2 lo,V2 hi,int detail) {
    auto ridge=[&](float start,float end) {
        // One extra section on either side gives matching normals at
        // tile borders, even when the two tiles have different detail.
        constexpr float HillGrain=Grain*.3f; // At this range the cracks of the stone read as crags.
        auto prev=hillRows(start-HillStep),row=hillRows(start);
        float origin=std::floor(start*HillGrain);
        int steps=int(std::ceil((end-start)/HillStep));
        std::uint32_t last=0;
        for (int i=0;i<=steps;++i) {
            float s=std::min(start+HillStep*i,end);
            // The end cells only span 12 m. Use the same 16 m normal
            // sample as their neighbors, then clip the mesh to the edge.
            if (steps==1 && i==1) prev=hillRows(s-HillStep);
            auto next=hillRows(s+HillStep);
            float v=0;
            auto first=std::uint32_t(g.mesh.vertices.size());
            for (int j=0;j<HillRows;++j) {
                V3 p=row[j];
                if (j) v+=len(p-row[j-1])*HillGrain;
                V3 n=unit(cross(next[j]-prev[j],row[std::min(j+1,HillRows-1)]-row[std::max(j-1,0)]),Up);
                Mat m=hillCover(p,n,len((p-row[0]).xy()));
                m.color=mixColor(valleyFloor(p.xy(),forecourt(p.xy())).color,m.color,smooth(0,5,p.z-Shelf));
                g.vertex(p,n,{s*HillGrain-origin,v},m);
                if (i && j) {
                    g.face(last+j-1,first+j-1,first+j);
                    g.face(last+j-1,first+j,last+j);
                }
            }
            if (i<steps) {
                if (s+HillStep>end) next=hillRows(end);
                // The last range is too far away for single trees.
                for (int j=1;j+1<HillRows;++j) {
                    const float run=len((row[j]-row[0]).xy());
                    if (run<1240) hillWood(g,row[j],next[j],next[j+1],row[j+1],run,unsigned(int(s)+9000)*64u+unsigned(j),detail);
                }
            }
            last=first;
            prev=row;
            row=next;
        }
    };
    if (lo.y==MapLow.y) ridge(-hi.x,-lo.x);
    const float south=std::min(hi.y,CityEdge);
    if (lo.x==MapLow.x && lo.y<south) ridge(SideOrigin+lo.y,SideOrigin+south);
    if (hi.x==CityEast && lo.y<south) ridge(-SideOrigin-south,-SideOrigin-lo.y);

    // Cover the camera's 26 km sky dome even 14 km offshore. Only a few
    // boundary cells own the sea, so most tiles retain tight culling bounds.
    constexpr float horizon=42000,panel=3024; // Whole 12 m repeats.
    auto sheet=[&](V2 a,V2 b) {
        for (float y=a.y;y<b.y;y+=panel) for (float x=a.x;x<b.x;x+=panel) {
            const V2 p{x,y},q{std::min(b.x,x+panel),std::min(b.y,y+panel)};
            const V2 phase{std::floor(p.x/12),std::floor(p.y/12)};
            g.quad({p,0},{q.x,p.y,0},{q,0},{p.x,q.y,0},Basin,(q-p)/12,p/12-phase);
        }
    };
    for (float side : {-1.f,1.f}) {
        const float shore=side<0 ? MapLow.x : CityEast,edge=side<0 ? MapLow.x : MapHigh.x;
        const float x=side<0 ? lo.x : hi.x;
        auto beside=[&](float from,float top,float base) {
            if (side<0) sheet({-horizon,top},{from,base});
            else sheet({from,top},{horizon,base});
        };
        if (x==shore) {
            if (lo.y==MapLow.y) beside(0,-horizon,MapLow.y);
            if (lo.y==0) beside(shore,MapLow.y,CityEdge);
            if (lo.y<CityEdge && hi.y>=CityEdge) {
                const V2 a{shore,CityEdge},b{shore+side*1650,CityEdge};
                seawall(g,side<0 ? a : b,side<0 ? b : a,2);
                // Close the flat cape past the armour stone, including the final slope below sea level.
                const auto tip=hillRows(-side*CapeStation);
                V3 start{b,Shelf};
                for (V3 end:tip) {
                    if (side*(end.x-start.x)<=0) continue;
                    const V3 l=side<0 ? end : start,r=side<0 ? start : end;
                    g.quad({r.xy(),-4},{l.xy(),-4},l,r,bedrock(0x66777d,.57f),{(r.x-l.x)*Grain,3});
                    start=end;
                }
            }
        }
        if (x==edge && lo.y==CityEdge) beside(edge,CityEdge,MapHigh.y);
        if (x==edge && hi.y==MapHigh.y) beside(0,MapHigh.y,horizon);
    }
}

// Clumps of firs break up the grass inside the oval. They stay low, so the stands see over them.
void copses(Geo g,const City& city,V2 lo,int detail) {
    using namespace speedway;
    Rng rng{mixBits(cellKey(cellCoord(lo.x+1),cellCoord(lo.y+1))^0x51feu)};
    auto within=[](V2 p,V2 center,V2 half) {return std::abs(p.x-center.x)<half.x && std::abs(p.y-center.y)<half.y;};
    for (int i=0;i<160;++i) {
        const V2 p=lo+V2{rng.value(),rng.value()}*CellSize;
        Rng tree{rng.next()};
        const float h=tree.range(4,8);
        if (std::any_of(Campgrounds.begin(),Campgrounds.end(),[&](const Site& site) {return within(p,site.center,site.half+V2{3,3});})) continue;
        if (patchy(p,38)<.66f || nearest(p).offset>-90 || (detail==2 && h<6) || waterAt(p)) continue;
        if (len(p-Hologram)<140 || within(p,from(80,-235),{250,45}) ||
            within(p,Paddock.center,Paddock.half+V2{60,45}) || std::abs(p.y-TunnelRoad)<25) continue;
        const auto& rows=shoulders();
        if (std::any_of(rows.begin(),rows.end(),[&](const Shoulder& row) {return len2(row.p.xy()-p)<34*34;})) continue;
        if (grip(p)!=TurfGrip || !hasClearance(city,p)) continue;
        const V3 foot{p,city.landHeight(p)};
        const auto first=g.mesh.vertices.size();
        fir(g,foot,h,detail,tree);
        if (!detail && !g.mesh.layout) for (int k=0;k<4;++k) {
            const V2 at=p+dir(tree.range(0,Tau))*tree.range(.6f,3.4f);
            clump(g,{at,city.landHeight(at)},tree.range(.3f,.75f),k ? Picture::Tuft : Picture::Shrub,tree,0);
        }
        // Lamps in the grass light them from below.
        for (Vertex& v:std::span{g.mesh.vertices}.subspan(first)) {
            v.mat.color=mixColor(v.mat.color,0x4fb8a8,.3f);
            v.mat.glow=lerp(1.1f,.12f,sat((v.p.z-foot.z)/h))*(v.mat.surface==Surface::Foliage ? 1.f : .28f);
        }
    }
}

} // namespace

bool Cell::onPromenade(V2 point) const {
    // Test only the compact footprint, independent of render detail.
    // Allow for rounding where a driveway knot splits the walk edge.
    const auto inside = [](V2 a,V2 b,V2 q) {
        const V2 e = b-a;
        const float side = cross(e,q-a);
        return side >= 0 || side*side <= (.00035f*.00035f)*len2(e);
    };
    for (const auto& face : promenades) {
        const V2 a=face[0].xy(), b=face[1].xy(), c=face[2].xy();
        if (inside(a,b,point) && inside(b,c,point) && inside(c,a,point)) return true;
    }
    return false;
}

float City::landHeight(V2 point,V2* slope) const {
    if (slope) *slope={};
    if (const auto* park=stuntParkAt(point)) {
        const V2 local=point-park->center;
        return Shelf+park->rise(local,slope);
    }
    constexpr float absent=-10.f;
    for (const Garage& room:Garages) if (len2(point-room.pad.p.xy())<300 && room.floor(point)) return room.pad.p.z;
    if (waterAt(point)) return absent;
    const int x=cellCoord(point.x),y=cellCoord(point.y);
    const auto owner=cells.find(cellKey(x,y));
    if (owner==cells.end()) return absent;
    const bool raised=owner->second.onPromenade(point);
    if (raised && !gradedDistrict(owner->second)) return 6.f;
    if (point.y>CityEdge) {
        if (speedway::cut(point)) return absent;
        const auto rise=point.x>speedway::Low.x ? speedway::rise : skyport::rise;
        const float lift=rise(point);
        if (lift!=0 && slope) {
            constexpr float e=.4f;
            auto fall=[&](V2 d) {return (rise(point+d*e)-rise(point-d*e))/(2*e);};
            *slope={fall({1,0}),fall({0,1})};
        }
        return Shelf+lift;
    }
    float height=cutRow(y) && !owner->second.ground.empty() ? absent : Shelf;
    auto sample=[&](const Cell& cell) {
        std::span ground{cell.ground};
        if (gradedDistrict(cell) && ground.size()==2*PavingSteps*PavingSteps) {
            if (cell.x!=x || cell.y!=y) return;
            const int i=int((point.x-x*CellSize)/PavingStep);
            const int j=int((point.y-y*CellSize)/PavingStep);
            ground=ground.subspan(2*(j*PavingSteps+i),2);
        }
        for (const auto& [a,b,c] : ground) sampleGround(point,a,b,c,height,slope);
    };
    sample(owner->second);
    if (raised) return height+WalkRise;

    // A pass section belongs to its middle span, up to 4 m from the
    // section midpoint. Its far toe reaches 17 m beyond the 7 m half span.
    // The garage pad is longer and belongs to the launch apron cell.
    const bool nearGarage=len2(point-garage.p.xy())<CellSize*CellSize;
    if (!nearGarage && point.y>=-340) return height;
    const float reach=nearGarage ? CellSize*.5f : 30.f;
    for (int j=cellCoord(point.y-reach);j<=cellCoord(point.y+reach);++j)
        for (int i=cellCoord(point.x-reach);i<=cellCoord(point.x+reach);++i) {
            if (i==x && j==y) continue;
            auto other=cells.find(cellKey(i,j));
            if (other!=cells.end()) sample(other->second);
        }
    return height;
}

float flightSurface(const City& city,V2 point) {
    if (point.y<=CityEdge && (point.y<MapLow.y || point.x<=MapLow.x || point.x>=CityEast)) {
        constexpr float reach=OuterRun+OuterVariation;
        if (std::abs(point.x)>CityEast+reach || point.y<MapLow.y-reach) return 0;
        return headlandHeight(point);
    }
    if (point.x<MapLow.x || point.x>=MapHigh.x || point.y>=MapHigh.y) return 0;
    return std::max(city.landHeight(point),waterLevel(point));
}

// One paving for a whole cell, because a triangle has room for only one.
Mat forecourt(V2 p,bool raised) {
    switch (zoneAt(cellCenter(cellCoord(p.x),cellCoord(p.y)))) {
        case Zone::Crown: return paved(Cover::Flags,0x94938a,.62f);
        case Zone::Lantern: return paved(Cover::Setts,0x857e78,.66f);
        case Zone::Helix: return paved(Cover::Pavers,0x98978c,.6f);
        case Zone::Highbank: return paved(Cover::Pavers,0x8f776a,.68f);
        case Zone::Northline: return paved(Cover::Slabs,0x8c8b84,.72f);
        case Zone::Kiln: return raised ? paved(Cover::Cast,0x7b7b7a,.7f) : Mat{0x7b7b7a,.7f,YardPaving,0,Surface::Concrete};
        case Zone::Breakwater: if (!raised) return {0x868583,.66f,YardPaving,0,Surface::Concrete}; break;
        default: break;
    }
    return paved(Cover::Cast,0x868784,.62f);
}

void shoreRocks(const City& city,Cell& cell) {
    const V2 lo{cell.x*CellSize,cell.y*CellSize},hi{lo.x+CellSize,std::min(MapHigh.y,lo.y+CellSize)};
    if (hi.y<=1790 || hi.y<=lo.y || hi.x<=MapLow.x || lo.x>=(lo.y<CityEdge ? CityEast : MapHigh.x) || gradedDistrict(cell)) return;
    Cell shore;
    Tile plan;
    plan.mesh.layout=&shore; // The ground of the cell is laid out already.
    const Geo g{plan.mesh};
    if (!openCut(g,city,cell,lo,hi,0)) coast(g,lo,hi,0);
    cell.fixtures.insert(cell.fixtures.end(),shore.fixtures.begin(),shore.fixtures.end());
}

void terrainGeometry(Tile& out,const City& city,const Cell& cell,int detail) {
    Geo g{out.mesh};
    // East of the city the highlands run down to the sea, so those cells start at its edge.
    const bool beyond=cell.x*CellSize>=CityEast;
    V2 lo{cell.x*CellSize,std::max(beyond ? CityEdge : MapLow.y,cell.y*CellSize)};
    V2 hi{(cell.x+1)*CellSize,std::min(MapHigh.y,(cell.y+1)*CellSize)};
    if (lo.x>=MapHigh.x || hi.x<=MapLow.x || hi.y<=lo.y) return;
    // Use one world projection across cell edges, with a local integer
    // offset to keep the half-precision texture coordinates small.
    const V2 phase{std::floor(lo.x/2.4f),std::floor(lo.y/2.4f)};
    const bool graded=gradedDistrict(cell) && !g.mesh.layout && !cell.promenades.empty();
    if (lo.y<-896 || (lo.y<-340 && (lo.x<-2800 || hi.x>2800))) {
        int budget=detail==0 ? 1800 : detail==1 ? 220 : 20;
        if (lo.y==MapLow.y) budget-=8;
        if (lo.x==MapLow.x || hi.x==CityEast) budget-=8;
        int spare=retainingWalls(g,city,cell,detail,budget);
        upland(g,city,cell,lo,hi,detail,spare);
    } else if (gradedDistrict(cell)) {
        if (graded) districtSurface(g,cell,lo,detail,phase);
        else districtPaving(g,lo,detail);
    } else if (!openCut(g,city,cell,lo,hi,detail) && !g.mesh.layout) {
        const auto first=g.mesh.vertices.size(),start=g.mesh.indices.size();
        coast(g,lo,hi,detail);
        if (detail==2) shareShore(g.mesh,first,start);
        berths(g,lo,hi,detail);
    }
    if (zoneAt(cellCenter(cell.x,cell.y))==Zone::Speedway) copses(g,city,lo,detail);
    if (cell.x==cellCoord(city.garage.p.x) && cell.y==cellCoord(city.garage.p.y))
        garageBase(g.local(city.garage.p,city.garage.yaw),detail);
    if (!g.mesh.layout) {
        if (!graded) {
            for (const auto& [a,b,c]:cell.promenades) levelWalk(g,phase,a.xy(),b.xy(),c.xy());
        }
        headlands(g,lo,hi,detail);
    }
}

} // namespace night

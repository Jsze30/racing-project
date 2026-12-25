#include "NSMesh.h"
#include "NSSkyport.h"
#include "NSSpeedway.h"
#include <map>

namespace night {
namespace {

constexpr float CoastStep = 16.f;
constexpr float Bank=7; // Reach of the Skyport's rubble slope beyond the edge of the turf.
constexpr Mat Paving{0x595c60,.54f,0,0,Surface::Concrete};
constexpr Mat Basin{0x163441,.16f,.28f,0,Surface::Water};
constexpr Mat Granite{0x424a50,.81f};
constexpr Mat Caisson{0x757977,.66f,0,0,Surface::Concrete};

constexpr Mat bedrock(RGB color,float rough) { return {color,rough,0,0,Surface::Rock}; }
constexpr float Grain=1/3.2f;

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

// Grass covers the Skyport, and the city's last row of cells along the sound.
constexpr float Green=CityEdge-CellSize;

void rectangle(Geo g,V2 a,V2 b,float z,Mat m) {
    if (a.x>=b.x || a.y>=b.y) return;
    if (g.mesh.layout) {
        groundQuad(*g.mesh.layout,g.frame.point({a,z}),g.frame.point({b.x,a.y,z}),
                   g.frame.point({b,z}),g.frame.point({a.x,b.y,z}));
        return;
    }
    float scale=m.surface==Surface::Water ? 1/12.f : 1/6.f;
    if (m.surface!=Surface::Water && a.y>=Green) {
        // Turf changes color over tens of metres.
        const int n=std::max(1,int((b.x-a.x)/32));
        const V2 origin{2*std::floor(a.x*.5f),2*std::floor(a.y*.5f)};
        const auto first=std::uint32_t(g.mesh.vertices.size());
        for (int j=0;j<=n;++j) for (int i=0;i<=n;++i) {
            const V2 p{lerp(a.x,b.x,float(i)/n),lerp(a.y,b.y,float(j)/n)};
            g.vertex({p,z},Up,(p-origin)*TurfGrain,airfieldTurf(p));
            if (!i || !j) continue;
            const std::uint32_t c=first+j*(n+1)+i;
            g.face(c-n-2,c-n-1,c);
            g.face(c-n-2,c,c-1);
        }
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
        RGB stone=mixColor(0x53626b,0x949589,rng.value());
        // Carry the bedding over the crest. The foot stays in the splash zone.
        V2 origin=g.frame.point(foot).xy()*.4f;
        origin={std::floor(origin.x),std::floor(origin.y)};
        auto uv=[&](V3 p) { return g.frame.point(p).xy()*.4f-origin; };
        auto top=g.vertex(peak,Up,uv(peak),bedrock(tint(stone,1.12f),.54f));
        Mat wet=bedrock(tint(stone,.56f),.22f);
        for (int j=0;j<5;++j) {
            V2 radial=dir(j*Tau/5);
            V3 p=foot+V3{radial*size,0};
            g.vertex(p,{radial,.41f},uv(p),wet);
        }
        for (int j=0;j<5;++j) g.face(top+1+j,top+1+(j+1)%5,top);
    }
}

void outcrop(Geo g,float width,float depth,float height,Rng& source,int detail,float shelter=0);

// Armour stone on the bank around the reclaimed island: blocks bedded in courses down to the tide.
void armourStone(Geo g,float length,int detail,Rng& rng) {
    if (detail==2) return;
    const float pitch=detail ? 4.6f : 2.7f;
    const int count=std::max(1,int(length/pitch));
    for (int row=0;row<(detail ? 2 : 3);++row) {
        const float t=(row+.5f)/(detail ? 2 : 3);
        for (int i=0;i<count;++i) {
            const float width=pitch*rng.range(.42f,.66f),depth=width*rng.range(.6f,.95f);
            const V3 foot{length*(i+rng.range(.2f,.8f))/count,-Bank*t-depth,lerp(Shelf-.35f,-.5f,t)-.2f};
            outcrop(g.local(foot,Pi+rng.range(-.5f,.5f)),width,depth,width*rng.range(.5f,.85f),rng,detail);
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
            auto foot=wall.vertex({x,0,-.4f},{0,-1,0},{u,-.4f*Grain},bedrock(0x374745,.22f));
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
                const auto low=wall.vertex({x,-Bank,-.8f},out,{u,-Bank*.36f},bedrock(0x3f4b49,.24f));
                wall.vertex({x,0,Shelf},out,{u,0},bedrock(0x868a82,.62f));
                return low;
            };
            const auto a0=toe(a,0),b0=toe(b,length);
            wall.face(a0,b0,b0+1);
            wall.face(a0,b0+1,a0+1);
            armourStone(wall,length,detail,rng);
        } else if (length>1) riprap(wall,length,detail,rng);
        return;
    }
    // Light the wall under the coping every fourth panel. Bake the pool
    // into the wall so it survives when the lens falls below one pixel.
    float along=std::abs(b.x-a.x)>std::abs(b.y-a.y) ? mid.x : mid.y;
    float low=detail==2 ? -.4f : 1.28f,high=detail==2 ? Shelf : Shelf-.35f;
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
    band(-.4f,1.28f,{0x334744,.33f});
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
    const bool turf=!wet && points[0].y+points[1].y+points[2].y>3*Green;
    const V2 origin{2*std::floor(points[0].x*.5f),2*std::floor(points[0].y*.5f)};
    std::uint32_t base=static_cast<std::uint32_t>(g.mesh.vertices.size());
    for (int i=0;i<count;++i)
        turf ? g.vertex({points[i],h},Up,(points[i]-origin)*TurfGrain,airfieldTurf(points[i]))
             : g.vertex({points[i],h},Up,points[i]*scale,wet ? Basin : Paving);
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
    if (size>CoastStep || (changes!=2 && size>1)) {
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
        const float north=road.path.front().y-road.halfWidth-1,south=road.path.front().y+road.halfWidth+1;
        if (north>=hi.y || south<=lo.y) continue;
        // The Speedway's ramp starts close to its shore.
        if (lo.y>=CityEdge && !g.mesh.layout) coast(g,lo,{start,hi.y},detail);
        else rectangle(g,lo,{start,hi.y},Shelf,Paving);
        rectangle(g,{end,lo.y},hi,Shelf,Paving);
        rectangle(g,{start,lo.y},{end,std::max(lo.y,north)},Shelf,Paving);
        rectangle(g,{start,std::min(hi.y,south)},{end,hi.y},Shelf,Paving);
        return true;
    }
    return false;
}

bool hasClearance(const City& city,V2 p) {
    if (launchRoom(p,3)) return false;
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
            auto inside=[&](const Lot& lot,float margin) {
                V2 delta=rotate(p-lot.base.xy(),-lot.yaw);
                return std::abs(delta.x)<lot.size.x*.5f+margin && std::abs(delta.y)<lot.size.y*.5f+margin;
            };
            for (int id : near->second.lots)
                if (city.lots[id].use!=Lot::Use::Infill && inside(city.lots[id],4)) return false;
            for (const Lot& lot : near->second.towers)
                if (inside(lot,7)) return false;
        }
    }
    return true;
}

// The stem of the fir cutout sits at bottom center. Narrow the tips
// without cropping the needles along either edge of the atlas quadrant.
void firFan(Geo g,V3 fork,V3 across,V3 peak,V3 tip,RGB color) {
    g.panel(peak-tip,peak+tip,fork+across,fork-across,{color,.67f,0,.18f,Surface::Foliage},
            {.504f,.504f},{.996f,.504f},{.996f,.996f},{.504f,.996f});
}

// Looking uphill, the woody spine is visible below the lowest sprays.
// A smaller shoot turns out of the plane of the hanging branch.
void firLimb(Geo g,V3 joint,V3 limb,V3 spread,RGB color,Mat bark) {
    float radius=len(limb);
    V3 collar=Up*(radius*.033f)+spread*.028f;
    g.tri(joint-collar,joint+collar,joint+limb*.56f,bark);
    V3 fork=joint+limb*.12f;
    firFan(g,fork,spread*.87f,joint+limb,spread*.63f,color);
    V3 shoot=joint+limb*.32f;
    V3 wing{spread.xy()*.29f,-std::copysign(radius*.185f,spread.z)};
    V3 tip=joint+limb*.92f+V3{spread.xy()*.61f,radius*.12f};
    firFan(g,shoot,wing,tip,wing*.53f,tint(color,1.12f));
}

} // namespace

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
        if (!passLayers) return;
    }
    Mat bark{0x403733,.77f,0,0,Surface::Concrete};
    if (!detail && passLayers) {
        // Pass placement counts faces. The top two whorls save eight,
        // split evenly between the stem here and the two lowest whorls.
        bark.color=mixColor(0x3b3532,0x605043,shade);
        g.cone(root,leader,trunkRadius,0,bark,5,false);
        for (int i=0;i<2;++i) {
            V3 knot=base+axis*(skirt*(.51f+.29f*i+.09f*shade));
            V3 stub{dir(angle+2.38f*i)*(1.65f+shade+.53f*i),shade-.71f*i};
            V3 collar=Up*(trunkRadius*.21f);
            g.tri(knot-collar,knot+collar,knot+stub*trunkRadius,bark);
        }
    } else if (!detail) g.cone(root,leader,trunkRadius,0,bark,3,false);
    else {
        V3 foot{dir(angle)*trunkRadius,0};
        g.tri(root-foot,root+foot,leader,bark);
        foot={right(foot.xy()),0};
        g.tri(root-foot,root+foot,leader,bark);
    }
    if (detail==2) {
        RGB needles=mixColor(0x284543,0x4b6759,shade);
        for (int i=0;i<3;++i) {
            float t=i*.275f;
            V3 arm{dir(angle+i*1.31f)*(width*(1-.82f*t)),0};
            V3 fork=base+axis*lerp(skirt,1.f,t);
            V3 peak=base+axis*lerp(skirt,1.f,std::min(1.f,t+.64f));
            g.tri(fork-arm*rng.range(.78f,1.12f)-Up*(h*.07f),fork+arm,peak,
                  {tint(needles,.68f+.42f*t),.78f});
        }
        return;
    }

    int layers=passLayers ? passLayers : 6;
    float twist=rng.range(1.14f,1.42f);
    RGB tone=mixColor(0x86aaba,0xc4e9ec,shade);
    for (int i=0;i<layers;++i) {
        Rng tier{rng.next()};
        float t=(i+tier.range(-.13f,.13f))/layers;
        float reach=width*(1-.61f*t-.34f*t*t)*tier.range(.86f,1.09f);
        V3 fork=base+axis*lerp(skirt,1.f,t);
        V2 arm=dir(angle+i*twist+tier.range(-.24f,.24f));
        // Taper each pair of branches toward the leader.
        float span=std::min(2.4f/layers,1-t);
        V3 peak=fork+axis*((1-skirt)*span);
        V3 across{arm*reach,reach*tier.range(-.22f,.22f)};
        V3 tip{across.xy()*(1-.96f*span/(1-t)),0};
        RGB fresh=tint(tone,tier.range(.79f,1.02f)+.19f*t);
        firFan(g,fork,across,peak,tip,fresh);
        // Older limbs hang under their own weight. Short new growth
        // turns upward. Keep the same main branches at middle distance.
        if (detail || i==layers-1 || (!passLayers && i%3)) continue;
        for (float side : {-1.f,1.f}) {
            if (!passLayers && side<0) continue;
            V2 out=rotate(right(arm)*side,tier.range(-.36f,.36f));
            float radius=reach*tier.range(.85f,1.08f);
            V3 limb{out*radius,radius*(tier.range(-.39f,-.17f)+.55f*t)};
            V3 spread{right(out)*(.53f*radius),side*tier.range(.25f,.39f)*radius};
            V3 joint=fork+axis*(tier.range(.47f,.77f)/layers);
            RGB color=tint(fresh,tier.range(.81f,1.13f));
            if (passLayers && i<2) firLimb(g,joint,limb,spread,color,bark);
            else if (passLayers && i>=layers-3)
                firFan(g,joint,spread*.84f,joint+limb*.85f+Up*(radius*.38f),spread*.48f,color);
            else g.bough(joint+limb*.46f,spread,limb*.54f,3,color);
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

Mat valleySample(V2 p) {
    const float weight=woodland(p);
    if (weight==0) return Paving;
    const float moss=.5f+.28f*std::sin(p.x*.043f+p.y*.051f)+.22f*std::sin(p.y*.087f-p.x*.018f);
    Mat mat=Paving;
    mat.rough=lerp(Paving.rough,.84f+.08f*moss,weight);
    mat.color=mixColor(Paving.color,mixColor(0x253336,0x566143,moss),weight);
    return mat;
}

// Sample the same 32 m color field on the 8 m slope grid. Otherwise
// neighboring cells can meet at the same height with a visible color seam.
Mat valleyFloor(V2 p) {
    constexpr float pitch=CellSize/4;
    const V2 origin{std::floor(p.x/pitch)*pitch,std::floor(p.y/pitch)*pitch};
    const V2 t=(p-origin)/pitch;
    auto blend=[](Mat a,Mat b,float f) {
        return Mat{mixColor(a.color,b.color,f),lerp(a.rough,b.rough,f),0,0,Surface::Concrete};
    };
    auto row=[&](V2 a) {
        Mat left=valleySample(a);
        return t.x==0 ? left : blend(left,valleySample(a+V2{pitch,0}),t.x);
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

// Tilt the grain up both flanks of a slab. Switch to an end projection only
// where it would stretch too far, using the same planes at both distances.
void outcrop(Geo g,float width,float depth,float height,Rng& source,int detail,float shelter) {
    Rng rng{source.next()};
    RGB stone=mixColor(0x778999,0xb3a694,rng.value());
    RGB moss=mixColor(stone,0x6d8262,rng.range(.25f,.67f));
    V2 phase=V2{dot(g.frame.origin.xy(),g.frame.x.xy()),g.frame.origin.z}*.375f;
    phase-=V2{std::floor(phase.x),std::floor(phase.y)};
    // Follow the same wet runs as the cut behind the stone. Recessed
    // shelves hold moisture longer than the exposed ends of the bed.
    V3 origin=g.frame.origin;
    float seep=detail ? 0 : .5f+.5f*std::sin(origin.x*.24f+origin.y*.17f);
    float grain=.375f;
    V2 bedding{1,0};
    auto facet=[&](V3 a,V3 b,V3 c,float shade,float recess=0.f) {
        V3 n=unit(cross(b-a,c-a),Up);
        V3 slope{0,-std::copysign(.5f,n.y),.866f};
        bool flank=.866f*std::abs(n.y)+.5f*n.z>.46f;
        float ledge=smooth(.08f,.8f,n.z);
        RGB color=detail ? mixColor(stone,moss,smooth(.52f,.92f,n.z)) : stone;
        auto corner=[&](V3 v) {
            float dry=smooth(-.36f,height*.78f,v.z);
            float light=(.54f+.54f*dry)*lerp(1.f,shade,.59f);
            V2 uv=flank ? V2{v.x,dot(v,slope)} : (std::abs(n.x)>std::abs(n.z) ? V2{v.y,v.z} : v.xy());
            V3 radial=unit(v-V3{0,-depth,height*.24f});
            float rough=.28f+.15f*dry+.21f*sat(n.z);
            RGB tone=color;
            if (!detail) {
                if (flank) uv={dot(bedding,uv),cross(bedding,uv)};
                float wet=seep*sat(.36f+.3f*shelter+.48f*recess-.32f*v.y/depth-.24f*dry);
                tone=mixColor(stone,moss,ledge*(.24f+.76f*wet)+.24f*wet);
                light*=1.f-.23f*wet;
                rough+=.08f-.19f*wet+.07f*ledge;
            }
            return g.vertex(v,n+radial*.43f,phase+uv*grain,bedrock(tint(tone,light),rough));
        };
        auto start=corner(a);
        corner(b);
        corner(c);
        g.face(start,start+1,start+2);
    };
    auto point=[&](V3 v) { return V3{v.x*width,-v.y*depth,v.z*height}; };
    float toe=-.52f-.25f*height;
    float split=rng.range(-.33f,.33f);
    float tilt=rng.range(-.31f,.31f);
    V3 a{-width,-depth*rng.range(.51f,1.23f),toe},b{width*split,0,toe};
    V3 c{width,-depth*rng.range(.54f,1.18f),toe},d{0,-2*depth,toe};
    V3 l=point({rng.range(-.83f,-.51f),rng.range(.54f,.97f),.53f-tilt});
    V3 r=point({rng.range(.48f,.84f),rng.range(.58f,1.12f),.54f+tilt});
    V3 peak=point({tilt,rng.range(.67f,1.06f),1});
    if (detail) {
        facet(b,a,l,.83f);
        facet(b,l,peak,1);
        facet(b,peak,r,.74f);
        facet(b,r,c,.92f);
        return;
    }
    V3 m=point({split*.72f,rng.range(.06f,.29f),rng.range(.27f,.74f)});
    V3 back=point({rng.range(-.22f,.22f),rng.range(1.39f,1.76f),rng.range(.31f,.8f)});
    grain=rng.range(.33f,.49f);
    bedding=unit(V2{r.x-l.x,.866f*(r.z-l.z)});
    facet(a,d,back,.73f);
    facet(a,back,l,.94f);
    facet(d,c,r,.84f);
    facet(d,r,back,.68f);
    facet(l,back,peak,.86f);
    facet(back,r,peak,1.03f);

    facet(b,a,l,.81f);
    if (height<2.f) {
        // Low stones have already shed the thin layers.
        facet(b,l,m,.98f);
        facet(c,b,m,.54f);
        facet(c,m,r,.82f);
        facet(m,l,peak,1.12f);
        facet(r,m,peak,.74f);
        return;
    }

    // The joint pinches out at the shoulders. Rain eats into the soft
    // bed beneath a harder lip, sometimes shearing away one end of it.
    float cut=depth*rng.range(.08f,.18f);
    float opening=cut*rng.range(.26f,.78f);
    float level=lerp(l.z,r.z,(m.x-l.x)/(r.x-l.x));
    m.z=lerp(level,m.z,.53f);
    auto edge=[&](V3 end) {
        float reach=rng.range(.16f,.64f);
        V3 low=lerp(m,end,reach);
        low.y+=depth*rng.range(.01f,.09f);
        low.z+=height*rng.range(-.074f,.038f);
        float gap=opening*rng.range(.41f,1.07f);
        // Leave room below the sloping crest even on a steeply tilted slab.
        float crest=lerp(end.z,peak.z,sat((low.x-end.x)/(peak.x-end.x)));
        low.z=std::min(low.z,crest-gap-.065f*height);
        V3 joint=low+V3{0,-cut*rng.range(.68f,1.4f),gap*.36f};
        V3 lip=low+V3{0,cut*rng.range(-.6f,.28f),gap};
        return std::array<V3,3>{low,joint,lip};
    };
    auto u=edge(l),v=edge(r);
    facet(b,l,u[0],.91f);
    facet(b,u[0],v[0],.74f);
    facet(c,b,v[0],.62f);
    facet(c,v[0],r,.88f);
    for (int k : {0,1}) {
        float shade=k ? .61f : .92f;
        facet(u[k],l,u[k+1],shade,.74f);
        facet(v[k],u[k],u[k+1],shade*.78f,1);
        facet(v[k],u[k+1],v[k+1],shade,.82f);
        facet(r,v[k],v[k+1],shade*.9f,.55f);
    }
    // A second, thinner parting steps back along one end of the cap.
    bool left=u[2].z<v[2].z;
    V3 flake=lerp(left ? u[2] : v[2],peak,rng.range(.09f,.26f));
    flake.y-=cut*rng.range(.3f,.83f);
    if (left) {
        facet(u[2],l,flake,1.14f);
        facet(v[2],u[2],flake,.78f,.63f);
        facet(flake,l,peak,.96f);
        facet(v[2],flake,peak,1.08f);
        facet(r,v[2],peak,.87f);
    } else {
        facet(u[2],l,peak,1.09f);
        facet(v[2],u[2],flake,.83f,.68f);
        facet(r,v[2],flake,1.13f);
        facet(flake,u[2],peak,.94f);
        facet(r,flake,peak,1.06f);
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
        RGB rock=mixColor(0xaba696,0x657889,damp);
        RGB moss=mixColor(rock,0x68795f,.53f);
        float v=len(row[1]-row[0])*Grain;
        auto first=g.vertex(row[0],face,{u,0},bedrock(tint(rock,.71f),.38f-.12f*damp));
        g.vertex(row[1],face,{u,v},bedrock(moss,.63f));
        g.vertex(row[1],back,{u,v},bedrock(moss,.63f));
        g.vertex(row[2],back,{u,v+len(row[2]-row[1])*Grain},bedrock(0x48544f,.7f));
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
    // the two firs add 52/18 and both banks add at most 48/12 (near/mid).
    auto first=g.mesh.indices.size();
    auto left=[&] { return budget-int((g.mesh.indices.size()-first)/3); };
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
            if (trees && height>11 && left()>=5) fir(g,a[1],height,detail,rng,7,drop);
            return;
        }
        if (trees && left()>=(detail ? 5 : 34)) {
            fir(g,a[1],height,detail,rng,7);
            budget+=detail ? 11 : 31;
        }
        if (p.z<22) return;
        Geo shoulder=g.local(p,heading(direction));
        float rise=(a[1].z+b[1].z)*.5f-p.z;
        if (rise>.3f) {
            if (i%7==3) {
                if (!detail && left()>=78) passAccess(shoulder.local({0,-5.22f,0}));
            } else if (trees && left()>=(detail ? 5 : 24)) {
                fir(g,lerp(a[1],b[1],.32f)-Up*.8f,lower,detail,rng,5);
                budget+=detail ? 7 : 21;
            }
        }
        if (detail || left()<30) return;
        auto c=bankProfile(city,road,i*step,1),d=bankProfile(city,road,(i+1)*step,1);
        if (c[1].z>c[0].z+.46f && d[1].z>d[0].z+.46f) {
            for (int j=-1;j<=1;++j) {
                if (j && rng.value()<.23f) continue;
                float along=j*3.7f+rng.range(-.66f,.66f);
                float s=mid+along;
                V2 tangent=unit(road.tangent(s).xy());
                V3 foot=road.at(s)+V3{right(tangent)*rng.range(5.98f,7.35f),0};
                Geo rock=g.local(foot,heading(tangent)+Pi+rng.range(-.32f,.32f));
                float width=rng.range(.53f,1.66f),depth=width*rng.range(.54f,.9f);
                outcrop(rock,width,depth,std::min(.66f,width*rng.range(.27f,.62f)),rng,detail);
                budget+=2; // Charge the same ten faces per loose stone to preserve placements.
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

// Two independent rows of rock at each mouth leave a vertical face with an
// opening for the lining. A continuous height field here would seal the bore.
void portalFace(Geo g,V3 lowA,V3 lowB,V3 highA,V3 highB,V3 end,float width,bool west) {
    auto piece=[&](V3 a,V3 b,V3 c,V3 d) {
        if (g.mesh.layout) {
            retainingFace(g,a,b,c,d,.12f);
            return;
        }
        if (west) {
            std::swap(a,b);
            std::swap(c,d);
        }
        auto uv=[&](V3 p) { return V2{p.y-end.y,p.z-end.z}*Grain; };
        g.panel(a,b,c,d,bedrock(0x768387,.49f),uv(a),uv(b),uv(c),uv(d));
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
    RGB moss=mixColor(0x394e47,0x74735b,seep);
    RGB shale=mixColor(0x586674,0x918e80,seep);
    const Mat soil=valleyFloor(p.xy());
    RGB color=mixColor(soil.color,mixColor(moss,shale,rock),rise);
    return bedrock(color,lerp(soil.rough,.4f+.32f*seep-.12f*rock,rise));
}

constexpr Mat Flags{0x777876,.63f,0,0,Surface::Concrete};
constexpr float WalkRise=.26f;
constexpr float PavingStep=8.f;
constexpr int PavingSteps=int(CellSize/PavingStep);

bool gradedDistrict(const Cell& cell) {
    const V2 center=cellCenter(cell.x,cell.y);
    return std::abs(center.x)>=896 && std::abs(center.x)<2176 && center.y>=128 && center.y<1024;
}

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
    auto corner=[&](int j,int i) {
        const V3 p=grid[j][i];
        const V3 dx=grid[j][i+1]-grid[j][i-1],dy=grid[j+1][i]-grid[j-1][i];
        return g.vertex(p,cross(dx,dy),p.xy()*(1/6.f),Paving);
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
            raised[i]=g.vertex(v.p+Up*WalkRise,v.n,v.p.xy()/2.4f-phase,Flags)+1;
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
                entry->second=g.vertex(q,n,p/2.4f-phase,Flags);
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
    for (V2 p:{a,b,c}) g.vertex({p,6.f},Up,p/2.4f-phase,Flags);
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
    if (flat && woodland(lo)==0 && woodland({hi.x,lo.y})==0) {
        if (!g.mesh.layout) rectangle(g,lo,hi,Shelf,Paving);
        return;
    }
    if (!flat && g.mesh.layout) g.mesh.layout->ground.reserve(g.mesh.layout->ground.size()+2*N*N);

    auto sample=[&](V2 p) {
        float z=terrainAt(p)-.26f;
        return V3{p,z-erosion(city,p,z)};
    };
    // Share grid vertices except where the rock meets a paved lot.
    std::uint32_t ids[N+1][N+2][2]{};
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
            id=g.vertex(p,normal,uv,rock ? hillside(p,normal) : valleyFloor(p.xy()))+1;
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
                bool rock=a.z>Shelf || p.z>Shelf || (lower ? d.z : b.z)>Shelf;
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
// cape (-8600) to the west (+8600), fanning out around both corners.
// Keep the shelf level through the last cells used by landHeight.
auto highlandProfile(float s) {
    float side=std::abs(s)-CityEast;
    V2 edge{clamp(-s,MapLow.x,CityEast),MapLow.y+std::max(0.f,side)};
    V2 out{std::copysign(smooth(-640,0,side),-s),-smooth(640,0,side)};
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
        V3{edge+out*(2450+120*fold),-3} // The far side runs into the sea, seen from the islands to the south.
    }};
}

// Short stands follow actual folds in the slope. Leave the rock ribs
// bare and let the leading firs break the outline in the low saddles.
void treeLine(Geo g,V3 a,V3 b,V3 c,V3 d,float s,int detail,bool crest) {
    float cover=relief(s+791,93)+.47f*relief(s-621,36);
    if (cover<(crest ? .24f : -.04f) || std::abs(s)>8240 ||
        std::abs(c.z-d.z)>14 || (crest && d.z>175)) return;
    Rng rng{mixBits(std::uint32_t(s+9000)^(crest ? 0x572f3u : 0x87b3u))};
    V3 across{unit((c-d).xy()),0};
    float depth=crest ? .97f : rng.range(.32f,.96f);
    float stand=rng.range(10,18)+3*cover;
    int count=2+rng.index(2);
    for (int i=0;i<count;++i) {
        float u=(i+rng.range(.12f,.88f))/count;
        float v=sat(depth+rng.range(-.1f,.1f));
        V3 root=groveRoot(a,b,c,d,u,v);
        float h=stand*rng.range(.54f,1.12f);
        Rng tree{rng.next()};
        if (!crest && detail<2) {
            fir(g,root,h,1,tree);
            continue;
        }
        V3 foot=root-Up*2,arm=across*(h*tree.range(.16f,.235f));
        V3 tip=root+Up*h+arm*tree.range(-.31f,.31f);
        RGB needles=mixColor(0x1b3032,0x40594f,tree.value());
        V3 normal=cross(across,Up)+Up*.42f;
        auto first=g.vertex(foot-arm,normal,{},{tint(needles,.63f),.84f});
        g.vertex(foot+arm,normal,{},{tint(needles,.81f),.84f});
        g.vertex(tip,normal,{},{needles,.8f});
        g.face(first,first+1,first+2);
    }
}

void headlands(Geo g,V2 lo,V2 hi,int detail) {
    auto ridge=[&](float start,float end) {
        // One extra section on either side gives matching normals at
        // tile borders, even when the two tiles have different detail.
        auto prev=highlandProfile(std::max(-8600.f,start-16)),row=highlandProfile(start);
        float origin=std::floor(start*Grain);
        int steps=int(std::ceil((end-start)/16));
        std::uint32_t last=0;
        for (int i=0;i<=steps;++i) {
            float s=std::min(start+16*i,end);
            // The end cells only span 12 m. Use the same 16 m normal
            // sample as their neighbors, then clip the mesh to the edge.
            if (steps==1 && i==1) prev=highlandProfile(std::max(-8600.f,s-16));
            auto next=highlandProfile(std::min(s+16,8600.f));
            float wet=.5f+.32f*relief(s-317,68)+.18f*relief(s+170,26);
            float fissure=smooth(-.65f,.65f,relief(s+760,103));
            RGB firs=mixColor(0x415649,0x1c3237,wet);
            RGB rock=mixColor(0x908a78,0x495c66,wet);
            float v=0;
            auto first=std::uint32_t(g.mesh.vertices.size());
            for (int j=0;j<int(row.size());++j) {
                V3 p=row[j];
                V3 along=next[j]-prev[j];
                V3 run=j ? p-row[j-1] : row[1]-p;
                if (j) v+=len(run)*Grain;
                // Preserve hard faces on the scarps and round the talus.
                if (j==4 || j==6) run=row[j+1]-p;
                else if (j==2 || j==3 || j==9) run=row[j+1]-row[j-1];
                V3 n=unit(cross(along,run),Up);
                float exposed=smooth(.9f,.47f,n.z);
                RGB tone=mixColor(firs,rock,exposed);
                if (j==0) tone=valleyFloor(p.xy()).color;
                if (j==1) tone=mixColor(firs,0x626548,.66f*fissure);
                if (j==4 || j==6) tone=tint(tone,1-(.28f+.23f*wet)*(.26f+.74f*fissure));
                if (j==5 || j==7) tone=mixColor(tone,rock,.38f*fissure);
                if (j>=8) tone=mixColor(tone,0x61738b,j>=11 ? .62f : .32f);
                g.vertex(p,n,{s*Grain-origin,v},bedrock(tone,.88f-exposed*(.15f+.24f*wet)));
                if (i && j) {
                    g.face(last+j-1,first+j-1,first+j);
                    g.face(last+j-1,first+j,last+j);
                }
            }
            if (i<steps) {
                if (s+16>end) next=highlandProfile(end);
                treeLine(g,row[1],next[1],next[2],row[2],s,detail,false);
                treeLine(g,row[6],next[6],next[7],row[7],s,detail,true);
            }
            last=first;
            prev=row;
            row=next;
        }
    };
    if (lo.y==MapLow.y) ridge(-hi.x,-lo.x);
    const float south=std::min(hi.y,CityEdge);
    if (lo.x==MapLow.x && lo.y<south) ridge(5900+lo.y,5900+south);
    if (hi.x==CityEast && lo.y<south) ridge(-5900-south,-5900-lo.y);

    // Open sea out to the horizon, past the flat ends of both capes. The
    // corner cells fill the corners of the sheet.
    constexpr float horizon=16000,cape=4700,panel=2000;
    auto sheet=[&](V2 a,V2 b) {
        for (float y=a.y;y<b.y;y+=panel) for (float x=a.x;x<b.x;x+=panel) {
            const V2 p{x,y},q{std::min(b.x,x+panel),std::min(b.y,y+panel)};
            const V2 phase{std::floor(p.x/12),std::floor(p.y/12)};
            g.quad({p,0},{q.x,p.y,0},{q,0},{p.x,q.y,0},Basin,(q-p)/12,p/12-phase);
        }
    };
    const bool bottom=hi.y==MapHigh.y;
    if (bottom) sheet({lo.x,hi.y},{hi.x,horizon});
    for (float side : {-1.f,1.f}) {
        const float shore=side<0 ? MapLow.x : CityEast,edge=side<0 ? MapLow.x : MapHigh.x;
        auto beside=[&](float from,float top,float base) {
            if (side<0) sheet({-horizon,top},{-from,base});
            else sheet({from,top},{horizon,base});
        };
        if ((side<0 ? lo.x : hi.x)==shore) {
            if (lo.y<south) beside(cape,lo.y,south);
            if (lo.y<CityEdge && hi.y>=CityEdge) {
                const V2 a{shore,CityEdge},b{shore+side*1650,CityEdge};
                seawall(g,side<0 ? a : b,side<0 ? b : a,2);
            }
        }
        if ((side<0 ? lo.x : hi.x)==edge && hi.y>CityEdge) beside(std::abs(edge),std::max(lo.y,CityEdge),bottom ? horizon : hi.y);
    }
}

// Clumps of firs break up the Speedway's open grass. They stay low inside the oval, so the stands see over them.
void copses(Geo g,const City& city,V2 lo,int detail) {
    using namespace speedway;
    Rng rng{mixBits(cellKey(cellCoord(lo.x+1),cellCoord(lo.y+1))^0x51feu)};
    auto within=[](V2 p,V2 center,V2 half) {return std::abs(p.x-center.x)<half.x && std::abs(p.y-center.y)<half.y;};
    for (int i=0;i<160;++i) {
        const V2 p=lo+V2{rng.value(),rng.value()}*CellSize;
        Rng tree{rng.next()};
        const float u=nearest(p).offset;
        const bool inside=u<0;
        const float h=inside ? tree.range(4,8) : tree.range(7,16);
        if (patchy(p,38)<(inside ? .66f : .58f) || (u>-90 && u<80) || (detail==2 && h<6) || waterAt(p)) continue;
        if (inside) {
            if (len(p-Hologram)<140 || within(p,from(80,-235),{250,45}) ||
                within(p,Paddock.center,Paddock.half+V2{60,45}) || std::abs(p.y-TunnelRoad)<25) continue;
            const auto& rows=shoulders();
            if (std::any_of(rows.begin(),rows.end(),[&](const Shoulder& row) {return len2(row.p.xy()-p)<34*34;})) continue;
        }
        if (grip(p)!=TurfGrip || !hasClearance(city,p)) continue;
        const V3 foot{p,city.landHeight(p)};
        const auto first=g.mesh.vertices.size();
        fir(g,foot,h,detail,tree);
        // Lamps in the grass light the ones inside the oval from below.
        if (inside) for (Vertex& v:std::span{g.mesh.vertices}.subspan(first)) {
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
        for (const auto& [a,b,c] : ground) {
            if (point.y<std::min({a.y,b.y,c.y}) || point.y>std::max({a.y,b.y,c.y}) ||
                point.x<std::min({a.x,b.x,c.x}) || point.x>std::max({a.x,b.x,c.x})) continue;
            V3 ab=b-a,ac=c-a;
            V3 n=cross(ab,ac);
            if (std::abs(n.z)<1.e-6f) continue;
            V2 delta=point-a.xy();
            float u=cross(delta,ac.xy())/n.z,v=cross(ab.xy(),delta)/n.z;
            if (u<-.00001f || v<-.00001f || u+v>1.00001f) continue;
            // Take the exposed surface where a rock bank or slab overlaps
            // the base. Never average across a portal or probe its far side.
            float z=a.z+u*ab.z+v*ac.z;
            if (z<=height) continue;
            height=z;
            if (slope) {
                // Limit the attitude on near-vertical rock, never its height.
                V2 grade=-n.xy()/n.z;
                *slope=len2(grade)>1 ? unit(grade) : grade;
            }
        }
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
        if (detail<2) {
            Rng rng{mixBits(cellKey(cell.x,cell.y)^0x4218du)};
            for (int i=0;i<(detail ? 3 : 9);++i) {
                V2 p=lo+V2{rng.range(12,116),rng.range(12,103)};
                if (p.y+12<hi.y && waterAt(p) && waterAt(p+V2{0,12}))
                    glints(g,p,{1,0},7,10,0x729aa9,detail ? 3 : 7,rng);
            }
        }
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

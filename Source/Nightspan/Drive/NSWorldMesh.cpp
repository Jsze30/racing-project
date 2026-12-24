#include "NSGame.h"
#include <map>

namespace night {

static void yards(Tile& tile,const City& city,const Cell& cell,int detail) {
    for (const Lot& lot : cell.yards) {
        switch (lot.use) {
            case Lot::Use::Loading: loadingGeometry(tile,city,lot,detail); break;
            case Lot::Use::Parking: parkingGeometry(tile,city,lot,detail); break;
            case Lot::Use::Court: courtGeometry(tile,city,lot,detail); break;
            case Lot::Use::Alley: alleyGeometry(tile,city,lot,detail); break;
            case Lot::Use::Building:
            case Lot::Use::Infill: break; // Infill uses the existing building index.
        }
    }
}

// Keep the whole block on the quay shelf. A road with no street curb
// (e.g. a cutting or an elevated ramp landing) can still cross a loop.
static bool clearBlock(const City& city,const Cell& cell,V2 lo,V2 hi,std::span<const V2> outline) {
    for (const auto& [a,b,c]:cell.ground) {
        if (a.z==Shelf && b.z==Shelf && c.z==Shelf) continue;
        if (std::max({a.x,b.x,c.x})>=lo.x && std::min({a.x,b.x,c.x})<=hi.x &&
            std::max({a.y,b.y,c.y})>=lo.y && std::min({a.y,b.y,c.y})<=hi.y) return false;
    }
    auto bucket=city.nearby.find(cellKey(cell.x,cell.y));
    if (bucket==city.nearby.end()) return true;
    for (Span span:bucket->second) {
        const Road& road=city.roads[span.road];
        const V3 a=road.path[span.segment],b=road.path[span.segment+1];
        if (road.deck!=Deck::Cutting && (std::min(a.z,b.z)>10 || std::max(a.z,b.z)<2)) continue;
        V2 normal=right(unit((b-a).xy()));
        const float dx=std::abs(normal.x)*road.halfWidth+1,dy=std::abs(normal.y)*road.halfWidth+1;
        if (std::max(a.x,b.x)+dx<lo.x || std::min(a.x,b.x)-dx>hi.x ||
            std::max(a.y,b.y)+dy<lo.y || std::min(a.y,b.y)-dy>hi.y) continue;
        // At a bend the street can pass through a corner of the
        // bounding box. Test the actual outline against its tangent.
        if (dot((lo+hi)*.5f-a.xy(),normal)<0) normal=-normal;
        for (V2 p:outline) if (dot(p-a.xy(),normal)<road.halfWidth+1) return false;
    }
    return true;
}

// Clip before triangulation. Neighbor cells intersect the same
// directed edges in the same axis order, with exact grid sites.
static void clipPromenade(std::vector<V2>& polygon,std::vector<V2>& scratch,int x,int y) {
    auto clip=[&](bool vertical,float plane,float sign) {
        if (polygon.empty()) return;
        auto distance=[&](V2 p){return sign*((vertical ? p.x : p.y)-plane);};
        scratch.clear();
        V2 a=polygon.back();
        for (V2 b:polygon) {
            const float u=distance(a),v=distance(b);
            if (u*v<0) {
                const double t=double(u)/(double(u)-v);
                if (vertical) scratch.emplace_back(plane,float(a.y+(double(b.y)-a.y)*t));
                else scratch.emplace_back(float(a.x+(double(b.x)-a.x)*t),plane);
            }
            if (v>=0) scratch.push_back(b);
            a=b;
        }
        polygon.swap(scratch);
    };
    clip(true,x*CellSize,1);
    clip(true,(x+1)*CellSize,-1);
    clip(false,y*CellSize,1);
    clip(false,(y+1)*CellSize,-1);
}

// Use a visible corner as the fan origin. Prefer the widest
// minimum triangle and abandon the whole block on a split clip.
static size_t fanOrigin(std::span<const V2> polygon) {
    float best=0;
    size_t root=polygon.size();
    const size_t n=polygon.size();
    for (size_t i=0;i<n;++i) {
        float score=CellSize*CellSize;
        for (size_t j=1;j+1<n;++j) {
            const V2 a=polygon[(i+j)%n]-polygon[i],b=polygon[(i+j+1)%n]-polygon[i];
            score=std::min(score,cross(a,b));
            if (score<=best) break;
        }
        if (score>best) {best=score;root=i;}
    }
    return root;
}

// A closed chain of full-width walks bounds the buildable side of the street.
// Keep the exact near-mesh toe, dropping only redundant points on straights.
static void fillBlock(City& city,std::span<const V2> chain) {
    if (chain.size()<3) return;
    std::vector<V2> outline;
    V2 lo=chain.front(),hi=lo;
    for (size_t i=0;i<chain.size();++i) {
        const V2 p=chain[i],a=chain[(i+chain.size()-1)%chain.size()],b=chain[(i+1)%chain.size()];
        if (waterAt((p+b)*.5f) || city.landHeight(p)!=Shelf) return;
        if (cross(p-a,b-p)==0 && dot(p-a,b-p)>0) continue;
        lo={std::min(lo.x,p.x),std::min(lo.y,p.y)};
        hi={std::max(hi.x,p.x),std::max(hi.y,p.y)};
        outline.push_back(p);
    }
    // Require a single positive turn around an interior point. This excludes
    // the exterior boundary and folded returns without rounding a corner.
    const V2 center=(lo+hi)*.5f;
    if (outline.size()<3 || city.landHeight(center)!=Shelf) return;
    int crossings=0;
    V2 prev=outline.back();
    for (V2 p:outline) {
        if (cross(p-prev,center-prev)<=0) return;
        if (prev.y<=center.y && p.y>center.y) ++crossings;
        prev=p;
    }
    if (crossings!=1) return;
    auto outside=[&](V2 p,float reach) {
        return p.x+reach<lo.x || p.y+reach<lo.y || p.x-reach>hi.x || p.y-reach>hi.y;
    };
    if (!outside(city.garage.p.xy(),80.f)) return;
    for (const Lot& lot:city.lots)
        if (lot.landmark==Landmark::Ferry && !outside(lot.base.xy(),len(lot.size)*.5f)) return;

    // Publish only after the last cell passes. An unsupported piece
    // leaves the original apron and ground intact around the whole loop.
    std::vector<std::pair<Cell*,std::array<V3,3>>> faces;
    std::vector<V2> polygon,scratch;
    for (int y=cellCoord(lo.y);y<=cellCoord(hi.y);++y) {
        for (int x=cellCoord(lo.x);x<=cellCoord(hi.x);++x) {
            const int key=cellKey(x,y);
            auto owner=city.cells.find(key);
            if (owner==city.cells.end()) return;
            Cell& cell=owner->second;
            if (!clearBlock(city,cell,lo,hi,outline)) return;
            polygon=outline;
            clipPromenade(polygon,scratch,x,y);
            const size_t n=polygon.size();
            if (n<3) continue;
            const size_t root=fanOrigin(polygon);
            if (root==n) return;
            // Match the 6 m shop datum. The 1.849 m apron bridges the
            // 30 mm avenue and 69 mm local crossfalls to the rear walk.
            auto vertex=[&](size_t i){return V3{polygon[(root+i)%n],6.f};};
            for (size_t j=1;j+1<n;++j)
                faces.push_back({&cell,{vertex(0),vertex(j),vertex(j+1)}});
        }
    }
    for (const auto& [cell,face]:faces) cell->promenades.push_back(face);
}

static void indexPromenades(City& city) {
    // Match shared toes exactly. Never span an unpaired end, even across
    // a short opening. A duplicate departure is not a safe continuation.
    std::map<std::pair<float,float>,const Curb*> starts;
    for (const auto& [key,cell]:city.cells) for (const Curb& c:cell.curbs) {
        auto level=[](V3 back,V2 run) {
            const float z=back.z+Curb::top;
            return z>=5.969f && z<=6.131f && std::abs(len(run)-1.849f)<.001f;
        };
        if (!level(c.backA,c.runA) || !level(c.backB,c.runB)) continue;
        const V2 p=c.backA.xy()+c.runA;
        // A driveway knot can round onto the end of the previous span.
        if (len2(p-(c.backB.xy()+c.runB))==0) continue;
        auto [it,unique]=starts.emplace(std::pair{p.x,p.y},&c);
        if (!unique) it->second=nullptr;
    }
    std::vector<V2> chain;
    for (auto& [start,edge]:starts) {
        chain.clear();
        const Curb* c=std::exchange(edge,nullptr);
        while (c) {
            chain.push_back(c->backA.xy()+c->runA);
            const V2 p=c->backB.xy()+c->runB;
            auto next=starts.find({p.x,p.y});
            if (next==starts.end()) break;
            if (next->first==start) {
                fillBlock(city,chain);
                break;
            }
            c=std::exchange(next->second,nullptr);
        }
    }
}

void indexFixtures(City& city) {
    for (Road& road:city.roads) road.driveways.clear();
    std::vector<std::pair<Cell*,std::size_t>> seats;
    // Reuse the generators so collision and artwork share the same road
    // stations, side, signs, clearance tests and deterministic variants.
    for (auto& [key, cell] : city.cells) {
        Tile plan;
        cell.fixtures.clear();
        cell.yards.clear();
        cell.curbs.clear();
        cell.ground.clear();
        cell.promenades.clear();
        plan.mesh.layout = &cell;
        terrainGeometry(plan, city, cell, 0);
        roadGeometry(plan, city, cell, 2);
        structureGeometry(plan, city, cell, 0);
        quayGeometry(plan, city, cell, 0);
        skylineGeometry(plan, city, cell, 0);
        for (int id : cell.lots) {
            const Lot& lot = city.lots[id];
            if (lot.landmark != Landmark::None) landmarkGeometry(plan, lot, 0);
        }
        streetFurniture(plan, city, cell, 0);
        const auto first=cell.fixtures.size();
        const auto count=streetProps(plan,city,cell,0);
        for (std::size_t i=0;i<count;++i) seats.emplace_back(&cell,first+i);
    }
    // All neighboring terrain and street furniture must be known before
    // allocating the gaps left between buildings and pedestrian approaches.
    buildYards(city);
    for (auto& [key, cell] : city.cells) {
        // Driveways can only be placed after reserving the original
        // sidewalks, hardware, terrain, walk paths and storefronts.
        if (std::any_of(cell.spans.begin(),cell.spans.end(),[&](Span span) {
                return !city.roads[span.road].driveways.empty();
            })) {
            Tile plan;
            Cell rebuilt;
            plan.mesh.layout = &rebuilt;
            roadGeometry(plan,city,cell,2);
            cell.curbs=std::move(rebuilt.curbs);
        }
    }
    indexPromenades(city);
    // Reserve the garden footprints before filling the block, then raise
    // the seats by exactly the amount of new paving underneath them.
    for (auto [cell,slot]:seats) {
        V3& p=cell->fixtures[slot].base;
        p.z+=city.landHeight(p.xy())-Shelf;
    }
    for (auto& [key, cell] : city.cells) {
        Tile plan;
        plan.mesh.layout = &cell;
        yards(plan,city,cell,0);
    }
}

Tile buildTile(const City& city, const Cell& cell, int detail, std::span<const Breakage> broken) {
    Tile result;
    result.mesh.broken = broken;
    terrainGeometry(result, city, cell, detail);
    roadGeometry(result, city, cell, detail);
    structureGeometry(result, city, cell, detail);
    spanGeometry(result, city, cell, detail);
    quayGeometry(result, city, cell, detail);
    streetProps(result, city, cell, detail);
    yards(result,city,cell,detail);
    skylineGeometry(result, city, cell, detail);
    elevatedTransit(result, city, cell, detail);
    streetFurniture(result, city, cell, detail);
    for (const int id : cell.lots) {
        const Lot& lot = city.lots[id];
        if (lot.landmark == Landmark::None) {
            const auto start=result.mesh.vertices.size();
            buildingGeometry(result, lot, detail);
            shopGeometry(result, city, lot, detail);
            // The ground-floor windows cast a soft pool onto the paving.
            // Follow each apron down to its actual foot rather than
            // projecting the whole pool onto the old harbor shelf.
            if (detail<2) {
                for (Vertex& v : std::span{result.mesh.vertices}.subspan(start)) {
                    if (v.mat.surface!=Surface::Spill || std::abs(v.p.z-(Shelf+.007f))>.0005f) continue;
                    const V3 at{v.p.xy(),6.f};
                    v.p.z=city.tireHeight(at,city.sample(at),0)+.007f;
                }
            }
            campaignGeometry(result, lot, detail);
        } else {
            landmarkGeometry(result, lot, detail);
        }
    }
    storyGeometry(result, city, cell, detail);
    result.mesh.broken = {};
    return result;
}

} // namespace night

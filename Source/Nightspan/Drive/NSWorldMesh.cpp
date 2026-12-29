#include "NSPlanting.h"
#include "NSBoat.h"
#include "NSGame.h"
#include "NSStreetside.h"
#include "NSPlaces.h"
#include <map>

namespace night {

void yardGeometry(Tile& tile,const City& city,const Lot& lot,int detail) {
    switch (lot.use) {
        case Lot::Use::Loading: loadingGeometry(tile,city,lot,detail); break;
        case Lot::Use::Parking: parkingGeometry(tile,city,lot,detail); break;
        case Lot::Use::Court: courtGeometry(tile,city,lot,detail); break;
        case Lot::Use::Alley: alleyGeometry(tile,city,lot,detail); break;
        case Lot::Use::Green: greenGeometry(tile,city,lot,detail); break;
        case Lot::Use::Works: worksGeometry(tile,city,lot,detail); break;
        case Lot::Use::Streetside: streetsideGeometry(tile,city,lot,detail); break;
        case Lot::Use::Building:
        case Lot::Use::Infill: break; // Infill uses the existing building index.
    }
}

static void skyportTile(Tile& tile,const City& city,const Cell& cell,int detail) {
    if ((cell.y+1)*CellSize<=CityEdge) return;
    airfieldGeometry(tile,city,cell,detail);
    skyportBuildings(tile,city,cell,detail);
    parkedAircraft(tile,city,cell,detail);
    garageGeometry(tile,city,cell,detail);
    speedwayGeometry(tile,cell,detail);
    arenaGeometry(tile,city,cell,detail);
}

static void yards(Tile& tile,const City& city,const Cell& cell,int detail) {
    for (const Lot& lot : cell.yards) yardGeometry(tile,city,lot,detail);
}

// Only the quay shelf and the district paving grid can support a walk.
// A cutting or an elevated ramp landing can cross a loop without a curb.
static bool clearBlock(const City& city,const Cell& cell,V2 lo,V2 hi,std::span<const V2> outline) {
    auto overlaps=[&](const std::array<V3,3>& face) {
        const auto& [a,b,c]=face;
        return std::max({a.x,b.x,c.x})>=lo.x && std::min({a.x,b.x,c.x})<=hi.x &&
               std::max({a.y,b.y,c.y})>=lo.y && std::min({a.y,b.y,c.y})<=hi.y;
    };
    if (std::any_of(cell.promenades.begin(),cell.promenades.end(),overlaps)) return false;
    float maxRise=0;
    constexpr int steps=int(CellSize/8.f);
    for (const auto& face:cell.ground) {
        if (!overlaps(face)) continue;
        for (V3 p:face) {
            if (p.z==Shelf) continue;
            // Upland can have the same triangle count, but not this profile.
            if (cell.ground.size()!=2*steps*steps || p.z!=Shelf+districtRise(p.xy())) return false;
            maxRise=std::max(maxRise,p.z-Shelf);
        }
    }
    auto bucket=city.nearby.find(cellKey(cell.x,cell.y));
    if (bucket==city.nearby.end()) return true;
    for (Span span:bucket->second) {
        const Road& road=city.roads[span.road];
        const V3 a=road.path[span.segment],b=road.path[span.segment+1];
        // Keep four metres above the highest possible finish in this cell.
        if (road.deck!=Deck::Ground && road.deck!=Deck::Cutting &&
            (std::min(a.z,b.z)>10.f+maxRise || std::max(a.z,b.z)<2.f)) continue;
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
static void fillBlock(City& city,std::span<const V2> chain,std::vector<std::vector<V2>>& blocks) {
    if (chain.size()<3) return;
    // The physical grid interpolates the authored rise between 8 m samples.
    auto supported=[&](V2 p) {return std::abs(city.landHeight(p)-Shelf-districtRise(p))<.035f;};
    std::vector<V2> outline;
    V2 lo=chain.front(),hi=lo;
    for (size_t i=0;i<chain.size();++i) {
        const V2 p=chain[i],a=chain[(i+chain.size()-1)%chain.size()],b=chain[(i+1)%chain.size()];
        if (waterAt((p+b)*.5f) || !supported(p)) return;
        if (cross(p-a,b-p)==0 && dot(p-a,b-p)>0) continue;
        lo={std::min(lo.x,p.x),std::min(lo.y,p.y)};
        hi={std::max(hi.x,p.x),std::max(hi.y,p.y)};
        outline.push_back(p);
    }
    // Require a single positive turn around an interior point. This excludes
    // the exterior boundary and folded returns without rounding a corner.
    const V2 center=(lo+hi)*.5f;
    if (outline.size()<3 || !supported(center)) return;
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
    // The terminal faces the garage across Ferry Street. Keep the whole
    // block beyond the outer edge of the merge, opposite the freight yard.
    if (!outside(city.garage.p.xy(),80.f)) {
        if (city.garage.road<0) return;
        const Road& apron=city.roads[city.garage.road];
        const V2 side=right(dir(city.garage.yaw));
        float limit=dot(city.garage.p.xy(),side);
        for (V3 p:apron.path) limit=std::min(limit,dot(p.xy(),side));
        for (V2 p:outline) if (dot(p,side)>=limit-apron.edgeRadius()) return;
    }
    // The concourse must contain the entire terminal footprint at the
    // datum of its ticket windows, gate readers and waiting seats.
    constexpr float finish=6.f;
    for (const Lot& lot:city.lots) {
        if (lot.landmark!=Landmark::Ferry || outside(lot.base.xy(),len(lot.size)*.5f)) continue;
        if (lot.base.z!=finish) return;
        const V2 front=dir(lot.yaw);
        const V2 x=front*(lot.size.x*.5f),y=right(front)*(lot.size.y*.5f);
        V2 a=outline.back();
        for (V2 b:outline) {
            const V2 normal=right(b-a);
            const float reach=std::abs(dot(normal,x))+std::abs(dot(normal,y));
            if (dot(normal,lot.base.xy()-a)<=reach) return;
            a=b;
        }
    }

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
            // Store only the footprint at the shop datum. Terrain supplies
            // the local grade for both the raised surface and tire contact.
            auto vertex=[&](size_t i){return V3{polygon[(root+i)%n],finish};};
            for (size_t j=1;j+1<n;++j)
                faces.push_back({&cell,{vertex(0),vertex(j),vertex(j+1)}});
        }
    }
    for (const auto& [cell,face]:faces) cell->promenades.push_back(face);
    blocks.push_back(std::move(outline));
}

// Returns the outline of every closed block.
static std::vector<std::vector<V2>> indexPromenades(City& city) {
    std::vector<std::vector<V2>> blocks;
    // Match shared toes exactly. Never span an unpaired end, even across
    // a short opening. A duplicate departure is not a safe continuation.
    std::map<std::pair<float,float>,const Curb*> starts;
    for (const auto& [key,cell]:city.cells) for (const Curb& c:cell.curbs) {
        auto fullWalk=[](V3 back,V2 run) {
            if (std::abs(len(run)-1.849f)>=.001f) return false;
            // Allow 2 mm for the road chord on the graded avenue crossfall.
            const float rise=districtRise(back.xy()+run);
            const float z=back.z+Curb::top-rise;
            return z>=(rise>0 ? 5.968f : 5.969f) && z<=6.131f;
        };
        if (!fullWalk(c.backA,c.runA) || !fullWalk(c.backB,c.runB)) continue;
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
                fillBlock(city,chain,blocks);
                break;
            }
            c=std::exchange(next->second,nullptr);
        }
    }
    return blocks;
}

void indexFixtures(City& city) {
    for (Road& road:city.roads) road.driveways.clear();
    skyportKerbs(city); // Known before any lamp is placed.
    garageKerbs(city);
    places::kerbs(city);
    stuntParkKerbs(city);
    rivetKerb(city);
    surveyKerb(city);
    // Cut the approach before the layout pass so lamps, posts and collision
    // agree with the pavement. Tidemark also needs a cut on the far bank.
    for (const Jump& jump:Jumps) {
        Road& road=city.roads[jump.road];
        if (road.deck!=Deck::Ground) continue;
        const Hit h=city.sample({jump.entrance,6},jump.road);
        const float side=cross(h.tangent.xy(),jump.direction)<0 ? -1.f : 1.f;
        road.driveways.push_back({h.s,side,jump.mouthWidth(),true});
    }
    city.roads[301].driveways.push_back({112.35f,1,7.2f});
    std::vector<std::pair<Cell*,std::size_t>> seats;
    // Reuse the generators so collision and artwork share the same road
    // stations, side, signs, clearance tests and deterministic variants.
    for (auto& [key, cell] : city.cells) {
        Tile plan;
        cell.fixtures.clear();
        cell.people.clear();
        cell.roofs.clear();
        cell.stays.clear();
        cell.yards.clear();
        cell.curbs.clear();
        cell.ground.clear();
        cell.promenades.clear();
        plan.mesh.layout = &cell;
        terrainGeometry(plan, city, cell, 0);
        roadGeometry(plan, city, cell, 2);
        structureGeometry(plan, city, cell, 0);
        transferGeometry(plan,city,cell,0);
        riseGeometry(plan,city,cell,0);
        ferryJumpGeometry(plan,city,cell,0);
        rivetGeometry(plan,city,cell,0);
        surveyGeometry(plan,city,cell,0);
        rampSigns(plan,city,cell,0);
        launchGeometry(plan,city,cell,0);
        stuntParkGeometry(plan,cell,0);
        parkEntries(plan,city,cell,0);
        quayGeometry(plan, city, cell, 0);
        skylineGeometry(plan, city, cell, 0);
        skyportTile(plan, city, cell, 0);
        for (int id : cell.lots) {
            const Lot& lot = city.lots[id];
            if (lot.landmark != Landmark::None) landmarkGeometry(plan, city, lot, 0);
        }
        storyGeometry(plan, city, cell, 0);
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
    buildBlocks(city,indexPromenades(city));
    // Garden seats already include the original grade. Add only the lift
    // at each seat, which may be across a cell boundary from its court.
    for (auto [cell,slot]:seats) {
        V3& p=cell->fixtures[slot].base;
        const auto owner=city.cells.find(cellKey(cellCoord(p.x),cellCoord(p.y)));
        if (owner!=city.cells.end() && owner->second.onPromenade(p.xy())) p.z+=6.f-Shelf;
    }
    fillOpenLand(city);
    streetsideLots(city);
    for (auto& [key, cell] : city.cells) {
        Tile plan;
        plan.mesh.layout = &cell;
        yards(plan,city,cell,0);
        ridgeWalkGeometry(plan,city,cell,0);
        promenadeGeometry(plan,city,cell,0);
        westsideGeometry(plan,city,cell,0);
        dock::dockGeometry(plan,city,cell,0);
        openGroundGeometry(plan,city,cell,0);
        shoreRocks(city,cell); // Last, since nothing on land has to keep clear of them.
    }
}

Tile buildTile(const City& city, const Cell& cell, int detail, std::span<const Breakage> broken) {
    Tile result;
    result.mesh.broken = broken;
    result.mesh.closeups = &result.closeups;
    terrainGeometry(result, city, cell, detail);
    roadGeometry(result, city, cell, detail);
    structureGeometry(result, city, cell, detail);
    spanGeometry(result, city, cell, detail);
    quayGeometry(result, city, cell, detail);
    rampSigns(result,city,cell,detail);
    launchGeometry(result, city, cell, detail);
    stuntParkGeometry(result,cell,detail);
    parkEntries(result,city,cell,detail);
    transferGeometry(result,city,cell,detail);
    riseGeometry(result,city,cell,detail);
    ferryJumpGeometry(result,city,cell,detail);
    rivetGeometry(result,city,cell,detail);
    surveyGeometry(result,city,cell,detail);
    promenadeGeometry(result, city, cell, detail);
    westsideGeometry(result, city, cell, detail);
    dock::dockGeometry(result, city, cell, detail);
    openGroundGeometry(result, city, cell, detail);
    streetProps(result, city, cell, detail);
    yards(result,city,cell,detail);
    ridgeWalkGeometry(result,city,cell,detail);
    skylineGeometry(result, city, cell, detail);
    skyportTile(result, city, cell, detail);
    elevatedTransit(result, city, cell, detail);
    streetFurniture(result, city, cell, detail);
    for (const int id : cell.lots) {
        const Lot& lot = city.lots[id];
        if (lot.landmark == Landmark::None) {
            const auto start=result.mesh.vertices.size();
            if (!detail && lot.use==Lot::Use::Building) wallFoot(Geo{result.mesh,pose(lot.base,lot.yaw)},city,lot);
            buildingGeometry(result, city, lot, detail);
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
            landmarkGeometry(result, city, lot, detail);
        }
    }
    storyGeometry(result, city, cell, detail);
    result.mesh.broken = {};
    result.mesh.closeups = nullptr;
    return result;
}

} // namespace night

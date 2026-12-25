#include "NSGame.h"
#include <tuple>

namespace night {

// Fronts face the street. The Exchange turns slightly within its plaza so that
// the split between its fins opens directly onto the high span.
static constexpr V2 bridgeCrest{-750,1318};
static constexpr V2 exchangeSite{-1410,-476};
static constexpr V2 marketSite{-1684,574};
static constexpr V2 ferrySite{-1002,1067};
static constexpr V2 craneSite{765,1260};
static constexpr V2 radarSite{-195,1050};
static constexpr V2 orbitSite{1420,-716};
static constexpr V2 stationSite{827,-1258};
static constexpr V2 relaySite{-1280,-1349};

static float streetReserve(const Road& road) {
    float margin=3.25f; // gutter, footway and room for projecting signs
    if (road.kind==Street::Ridge) margin=28;
    else if (road.kind==Street::Express || road.deck==Deck::Tunnel) margin=15;
    else if (road.kind==Street::Ramp || road.deck!=Deck::Ground) margin=12;
    else if (road.length()>350) margin=10;
    return road.halfWidth+margin;
}

// Separating axes of an oriented parcel and a finite segment. Expanding the
// parcel in both local axes also covers the joins between consecutive spans.
static bool cutsLot(const Lot& lot,V2 front,V2 a,V2 b,float padding) {
    V2 delta=(a+b)*.5f-lot.base.xy();
    V2 half=(b-a)*.5f;
    float depth=lot.size.x*.5f+padding, width=lot.size.y*.5f+padding;
    float dx=std::abs(dot(half,front)), dy=std::abs(cross(front,half));
    return std::abs(dot(delta,front))<=depth+dx
        && std::abs(cross(front,delta))<=width+dy
        && std::abs(cross(delta,half))<=depth*dy+width*dx;
}

static bool parcelsOverlap(V2 offset,V2 front,V2 sizeA,V2 other,V2 sizeB,float gap) {
    float c=std::abs(dot(front,other)), s=std::abs(cross(front,other));
    auto separated=[&](V2 axis,V2 size,V2 neighbor) {
        return std::abs(dot(offset,axis)) >= (size.x+c*neighbor.x+s*neighbor.y)*.5f+gap
            || std::abs(cross(axis,offset)) >= (size.y+c*neighbor.y+s*neighbor.x)*.5f+gap;
    };
    return !separated(front,sizeA,sizeB) && !separated(other,sizeB,sizeA);
}

static bool lotsConflict(const Lot& a,V2 front,const Lot& b) {
    float gap=1;
    if (a.zone==Zone::Helix || b.zone==Zone::Helix) gap=12;
    if (b.landmark!=Landmark::None) gap=std::max(gap,7.f);
    return parcelsOverlap(b.base.xy()-a.base.xy(),front,a.size,dir(b.yaw),b.size,gap);
}

static bool dryFootprint(const Lot& lot,V2 front) {
    V2 center=lot.base.xy();
    if (waterAt(center) || zoneAt(center)!=lot.zone) return false;
    // Check the complete perimeter with a dry strip wide enough to catch
    // re-entrant quay corners even between successive samples.
    V2 side=right(front);
    V2 x=front*(lot.size.x*.5f+3), y=side*(lot.size.y*.5f+3);
    auto dryEdge=[](V2 middle,V2 half) {
        int steps=static_cast<int>(std::ceil(len(half)/2));
        for (int i=0;i<=steps;++i) {
            V2 p=middle+half*(2.f*i/steps-1);
            if (std::abs(p.x)>3200 || std::abs(p.y)>2700 || waterAt(p)) return false;
        }
        return true;
    };
    return dryEdge(center-x,y) && dryEdge(center+x,y) && dryEdge(center-y,x) && dryEdge(center+y,x);
}

static bool preservesViews(const Lot& lot,V2 front,V2 garage) {
    V2 p=lot.base.xy();
    if (lot.zone==Zone::WestQuay) {
        // Protect the pullout, its eastbound taper and both edges of the
        // opening between the ferry hall and the decks south of the street.
        if (cutsLot(lot,front,garage-V2{38,0},garage+V2{64,0},15)
            || cutsLot(lot,front,garage,ferrySite,6)
            || cutsLot(lot,front,garage,{-900,1330},16)
            || cutsLot(lot,front,garage,bridgeCrest,16)) return false;
    }
    if (lot.zone==Zone::Breakwater && (std::abs(p.y-1350)<100
        || cutsLot(lot,front,bridgeCrest,radarSite,18))) return false;
    if (lot.zone==Zone::Kiln && cutsLot(lot,front,{350,1350},craneSite,30)) return false;
    if (lot.zone==Zone::Helix && cutsLot(lot,front,{1500,-380},orbitSite,18)) return false;
    if (lot.zone==Zone::Highbank && cutsLot(lot,front,relaySite,exchangeSite,70)) return false;
    return true;
}

static void frameExchange(Lot& lot,V2 front) {
    // Cap intervening roofs below the bottom of the slot, allowing for plant
    // on the roof and the nearest corner of the footprint.
    for (V3 eye : {V3{bridgeCrest,38},V3{relaySite,108},V3{-1750,-1450,18},V3{-1100,0,4}}) {
        if (!cutsLot(lot,front,eye.xy(),exchangeSite,40)) continue;
        V2 ray=exchangeSite-eye.xy();
        float t=sat((dot(lot.base.xy()-eye.xy(),unit(ray))-.5f*len(lot.size))/len(ray));
        float ceiling=lerp(eye.z,171.f,t)-lot.base.z-6;
        if (lot.height>ceiling) {
            float step=lot.zone==Zone::Lantern ? 3.3f : lot.zone==Zone::WestQuay ? 3.6f : 3.9f;
            lot.height-=step*std::ceil((lot.height-ceiling)/step);
        }
    }
}

static Lot streetLot(V2 p,std::uint32_t seed,float previousHeight,float blockRise,bool infill) {
    Lot lot;
    lot.zone=zoneAt(p);
    lot.seed=seed;
    Rng shape{mixBits(seed^0x6a102f37u)}, floors{mixBits(seed^0xa71dc8u)};
    auto bays=[&](int low,int high) { return 3.f*(low+shape.index(infill ? 2 : high-low+1)); };
    // Each side of a street has its own profile. Narrow plots step down
    // between the towers and the tallest buildings gather around local hubs.
    Rng mass{mixBits(seed^0x94e622c1u)};
    float rise=blockRise*mass.range(.48f,1.14f);
    auto roof=[&](float lowest,float step,int levels,float extra=0.f) {
        lowest+=step*std::round(extra*rise);
        int n=floors.index(levels);
        if (lowest+n*step==previousHeight) n=(n+1)%levels;
        return lowest+n*step;
    };
    switch (lot.zone) {
    case Zone::Skyport:
    case Zone::Speedway:
    case Zone::Crown: {
        lot.size=!infill && shape.index(7)==0 ? V2{54,72} : V2{bays(8,15),bays(7,17)};
        float distance=len(p-exchangeSite);
        float core=smooth(790,140,distance);
        float west=smooth(590,80,len(p-V2{-2050,-330}));
        float density=std::max(core,west*.86f);
        bool tower=lot.size.y>=30 && lot.size.x>=27 && mass.value()<.24f+.66f*density;
        float storeys=(12+23*density+14*west)*smooth(65,235,distance);
        lot.height=tower ? roof(15+3.9f*15,3.9f,10,storeys)
                         : roof(19.5f,3.9f,6,4+11*density);
        break;
    }
    case Zone::Lantern:
        lot.size={bays(5,8),bays(2,4)};
        lot.height=roof(4.5f+3*3.3f,3.3f,5,lot.size.y>=9 ? 7*smooth(125,350,len(p-marketSite)) : 0);
        break;
    case Zone::WestQuay: {
        lot.size={bays(7,13),bays(8,16)};
        // Only the quay hotels grow. The open ramp decks stay below 15 m.
        bool hotel=mixBits(seed^0x92837fu)%5>=3;
        lot.height=roof(7.2f,3.6f,3,hotel ? 20*smooth(260,580,len(p-ferrySite)) : 0);
        break;
    }
    case Zone::Breakwater:
        lot.size={bays(5,9),bays(6,12)};
        lot.height=roof(6,1.5f,4);
        break;
    case Zone::Kiln:
        lot.size={bays(11,22),bays(12,26)};
        lot.height=roof(10,1.5f,5,11*smooth(265,630,len(p-craneSite)));
        break;
    case Zone::Helix:
        lot.size={bays(8,13),bays(9,18)};
        lot.height=roof(16.8f,4.2f,4,(9+18*smooth(850,100,len(p-V2{1810,-360})))
                        *smooth(140,310,len(p-orbitSite)));
        break;
    case Zone::Northline:
        lot.size={bays(6,10),bays(5,10)};
        lot.height=roof(13.2f,3.3f,3,(6+16*smooth(740,100,len(p-V2{1410,-1370})))
                        *smooth(150,340,len(p-stationSite)));
        break;
    case Zone::Highbank:
        lot.size={bays(4,6),bays(4,7)};
        lot.height=roof(6.4f,3.2f,3);
        break;
    }
    return lot;
}

static float spanSearchRadius(const City& city) {
    float radius=0;
    for (const Road& road : city.roads) {
        float longest2=0;
        for (std::size_t i=1;i<road.path.size();++i)
            longest2=std::max(longest2,len2(road.path[i].xy()-road.path[i-1].xy()));
        // Spans belong to midpoint cells. Include the diagonal of the square
        // padding used by cutsLot even when the parcel is rotated.
        radius=std::max(radius,std::sqrt(longest2)*.5f+std::sqrt(2.f)*streetReserve(road));
    }
    return radius;
}

// Lot height includes the roof plant and aerials. Keep the same envelope
// for open courts, loading bays and entrances as for the tallest infill.
static constexpr float infillTop=12.f, roofGap=4.f;

static float clearanceTop(const Lot& lot) {
    return lot.base.z+std::max(lot.height,infillTop)+roofGap;
}

static bool clearOfStreet(const City& city,const Cell& cell,const Lot& lot,V2 front,const Road* entrance=nullptr) {
    for (Span span : cell.spans) {
        const Road& road=city.roads[span.road];
        if (&road==entrance) continue;
        if (road.deck==Deck::Viaduct && lot.landmark==Landmark::None) {
            // Bound the entire banked span, including portal beams and braces.
            const float low=std::min(road.path[span.segment].z,road.path[span.segment+1].z);
            const float soffit=low-.5f-5.5f;
            if (clearanceTop(lot)<=soffit) continue;
        }
        float clearance=streetReserve(road);
        // The relay house occupies the uphill shoulder of the straight at
        // P.View. Keep the full inside-bend sight reserve on the rest of the pass.
        if (lot.landmark==Landmark::Beacon && road.kind==Street::Ridge)
            clearance=road.halfWidth+8;
        V2 a=road.path[span.segment].xy(),b=road.path[span.segment+1].xy();
        if (cutsLot(lot,front,a,b,clearance)) return false;
        // On bends, also reserve the square ends in the street's own axes.
        if (lot.use!=Lot::Use::Building) {
            V2 delta=(a+b)*.5f-lot.base.xy();
            float length=len(b-a);
            float radius=clearance*std::sqrt(2.f)+.5f*(length+len(lot.size))+.2f;
            if (len2(delta)>radius*radius) continue;
            V2 axis=unit(b-a,V2{1,0});
            if (parcelsOverlap(delta,front,lot.size+V2{.242f,.242f},axis,
                               {length+2*clearance,2*clearance},0)) return false;
        }
    }
    return true;
}

static bool levelSite(const Lot& lot,V2 front) {
    if (lot.landmark==Landmark::Beacon) return true;
    V2 x=front*(lot.size.x*.5f), y=right(front)*(lot.size.y*.5f);
    for (V2 corner : {x+y,x-y,y-x,-x-y})
        if (std::abs(terrainAt(lot.base.xy()+corner)-lot.base.z)>1.25f) return false;
    return true;
}

static void reserveSites(auto& place) {
    constexpr float south=Pi*.5f;
    auto site=[&](Landmark id,Zone zone,V2 p,V2 size,float yaw,float height) {
        place(Lot{{{p,0},size,yaw,height},zone,id,mixBits(0x6e730100u+static_cast<unsigned>(id))});
    };
    site(Landmark::TwinCrown,Zone::Crown,exchangeSite,{54,72},heading(bridgeCrest-exchangeSite),216);
    site(Landmark::Market,Zone::Lantern,marketSite,{30,36},south,27);
    site(Landmark::Ferry,Zone::WestQuay,ferrySite,{42,96},south,21);
    site(Landmark::Radar,Zone::Breakwater,radarSite,{36,48},-south,50);
    site(Landmark::Crane,Zone::Kiln,craneSite,{78,96},south,72);
    site(Landmark::Laboratory,Zone::Helix,orbitSite,{72,84},south,114);
    site(Landmark::Station,Zone::Northline,stationSite,{84,135},0,30);
    site(Landmark::Beacon,Zone::Highbank,relaySite,{12,21},south,24);

    // Matched landings across a 30 m campus street and a 24 m ferry forecourt.
    place(Lot{{{1167,-540,0},{36,48},0,25.2f},Zone::Helix,Landmark::None,0xd5a31041u});
    place(Lot{{{1233,-540,0},{36,54},Pi,29.4f},Zone::Helix,Landmark::None,0xba934255u});
    place(Lot{{{-993,1127,0},{30,60},-south,14.4f},Zone::WestQuay,Landmark::None,0x73418fdau});
}

static float sideYard(Zone zone,Rng& rng) {
    switch (zone) {
    case Zone::Lantern: return rng.index(7)==0 ? 4.5f : 1.1f;
    case Zone::Kiln: return rng.range(9,22);
    case Zone::Helix: return rng.range(12.5f,18);
    case Zone::Crown: return rng.range(4,10);
    default: return rng.range(3,7);
    }
}

static std::uint32_t blockSeed(const Road& road,float side) {
    // Stable through road insertion, stream order and changes to other blocks.
    std::uint32_t seed=0x4e530001u;
    // The two halves of the seawall share both endpoints.
    for (V3 point : {road.path.front(),road.at(road.length()*.5f),road.path.back()}) {
        for (float v : {point.x,point.y})
            seed=mixBits(seed^static_cast<std::uint32_t>(std::lround(v*10)));
    }
    return mixBits(seed^(side>0 ? 0xb594f201u : 0x32de8a17u));
}

static bool nearLandmark(V2 p) {
    return len(p-ferrySite)<260 || len(p-stationSite)<150 || len(p-orbitSite)<140 || len(p-craneSite)<265;
}

static void buildFrontage(const Road& road,float side,bool infill,auto& place) {
    // Tidemark follows the old sea wall clockwise. Leave its promenade open.
    if (road.name=="Tidemark Drive" && side>0) return;
    if (infill && road.kind==Street::Ridge) return;
    std::uint32_t block=blockSeed(road,side);
    float blockRise=Rng{block}.range(.22f,1.18f);
    if (infill) block=mixBits(block^0xd8e043fdu);
    float setback=streetReserve(road);
    float cursor=road.kind==Street::Local ? 15.f : 21.f;
    if (infill) cursor-=5;
    float end=road.length()-cursor;
    float previousHeight=0;
    for (std::uint32_t i=0;cursor+6<=end;++i) {
        std::uint32_t seed=mixBits(block+i);
        Rng spacing{mixBits(seed^0x587aa325u)};
        V2 outward=right(unit(road.tangent(cursor).xy()))*side;
        V2 p=road.at(cursor).xy()+outward*(setback+12);
        Lot lot=streetLot(p,seed,previousHeight,blockRise,infill);
        Zone zone=lot.zone;
        float station=cursor+lot.size.y*.5f;
        if (cursor+lot.size.y>end) break;
        cursor+=infill ? lot.size.y*.5f : lot.size.y+sideYard(zone,spacing);
        if (infill && (zone==Zone::Highbank || zone==Zone::Breakwater || zone==Zone::Lantern
            || nearLandmark(p))) continue;

        V2 front=right(unit(road.tangent(station).xy()))*(-side);
        V2 street=road.at(station).xy();
        float yard=spacing.range(.6f,2);
        if (zone==Zone::Helix || zone==Zone::Kiln) yard+=spacing.range(4,11);
        if (zone==Zone::Crown) yard+=spacing.range(1,5);
        if (road.kind==Street::Ridge) {
            // Keep the switchbacks and lookout open. Housing follows the
            // flatter benches beyond the pass's graded earthworks.
            if (zone!=Zone::Highbank && zone!=Zone::Northline) continue;
            yard+=46;
            if (spacing.index(3)==0) continue;
        }
        V2 center=street-front*(setback+yard+lot.size.x*.5f);
        lot.base={center,0};
        lot.yaw=heading(front);
        previousHeight=lot.height;
        place(lot);
    }
}

static void markCorners(City& city,const auto& occupied,float reach) {
    // A second frontage needs a view from the junction into its first bay.
    // Test after placement so even a later side street can block that view.
    constexpr float setbackLimit=26, gapLimit=32, firstBay=5;
    const float search=reach+std::hypot(setbackLimit+firstBay,gapLimit);
    std::vector<int> nearby;
    for (int index=0;index<int(city.nodes.size());++index) {
        const Junction& node=city.nodes[index];
        if (node.roads.size()<3) continue;
        V2 p=node.p.xy();
        nearby.clear();
        for (int y=cellCoord(p.y-search);y<=cellCoord(p.y+search);++y) {
            for (int x=cellCoord(p.x-search);x<=cellCoord(p.x+search);++x) {
                auto it=occupied.find(cellKey(x,y));
                if (it!=occupied.end()) nearby.insert(nearby.end(),it->second.begin(),it->second.end());
            }
        }
        for (int id : nearby) {
            Lot& lot=city.lots[id];
            if (lot.landmark!=Landmark::None || std::abs(lot.base.z-node.p.z)>3) continue;
            V2 front=dir(lot.yaw), delta=p-lot.base.xy();
            float setback=dot(delta,front)-lot.size.x*.5f;
            float side=cross(front,delta);
            float gap=std::abs(side)-lot.size.y*.5f;
            if (setback<0 || setback>setbackLimit || gap<0 || gap>gapLimit) continue;
            auto alongside=[&](int road) {
                const Road& r=city.roads[road];
                return r.deck==Deck::Ground && dot(r.outwardAxis(index),front)<-.8f;
            };
            if (std::none_of(node.roads.begin(),node.roads.end(),alongside)) continue;
            V2 bay=lot.base.xy()+front*(lot.size.x*.5f-firstBay)+right(front)*std::copysign(lot.size.y*.5f,side);
            auto blocks=[&](int other) {
                const Lot& b=city.lots[other];
                return id!=other && cutsLot(b,dir(b.yaw),p,bay,.5f);
            };
            if (std::none_of(nearby.begin(),nearby.end(),blocks)) lot.streetSides[side>0]=true;
        }
    }
}

static void placeLots(City& city,const auto& reserved) {
    city.lots.clear();
    city.lots.reserve(5000);
    float reach=spanSearchRadius(city);
    std::unordered_map<int,std::vector<int>> occupied;
    auto place=[&](Lot lot) {
        V2 center=lot.base.xy(), front=dir(lot.yaw);
        lot.base.z=terrainAt(center);
        if (lot.landmark==Landmark::None) {
            if (!preservesViews(lot,front,city.garage.p.xy())) return;
            if (lot.zone==Zone::Crown || lot.zone==Zone::Lantern || lot.zone==Zone::WestQuay) {
                frameExchange(lot,front);
                if (lot.height<7) return;
            }
        }
        if (!dryFootprint(lot,front) || !levelSite(lot,front)) return;

        float radius=.5f*len(lot.size);
        float search=radius+reach;
        for (int y=cellCoord(center.y-search);y<=cellCoord(center.y+search);++y) {
            for (int x=cellCoord(center.x-search);x<=cellCoord(center.x+search);++x) {
                int key=cellKey(x,y);
                auto cell=city.cells.find(key);
                if (cell!=city.cells.end() && !clearOfStreet(city,cell->second,lot,front)) return;
                auto nearby=occupied.find(key);
                if (nearby==occupied.end()) continue;
                for (int id : nearby->second)
                    if (lotsConflict(lot,front,city.lots[id])) return;
            }
        }
        if (lot.landmark==Landmark::None &&
            reserved.blocked(center,front,lot.size,clearanceTop(lot))) return;
        reach=std::max(reach,radius+12);
        occupied[cellKey(cellCoord(center.x),cellCoord(center.y))].push_back(int(city.lots.size()));
        city.lots.push_back(lot);
    };

    reserveSites(place);
    // Give arterial corners priority over back streets. Order by coordinates
    // rather than graph insertion order before resolving competing parcels.
    std::vector<const Road*> streets;
    for (const Road& road : city.roads) {
        if (road.deck!=Deck::Ground || road.oneWay || road.length()<36) continue;
        if (road.kind==Street::Local || road.kind==Street::Avenue || road.kind==Street::Ridge)
            streets.push_back(&road);
    }
    auto order=[](const Road* road) {
        V2 a=road->path.front().xy(), b=road->path.back().xy();
        V2 mid=road->path[road->path.size()/2].xy();
        return std::tuple{road->kind!=Street::Avenue,a.y,a.x,b.y,b.x,mid.y,mid.x};
    };
    std::sort(streets.begin(),streets.end(),[&](auto a,auto b){ return order(a)<order(b); });
    // Fit compact plots only after all original frontages and skywalk
    // landings are occupied. Both passes use the same clearance checks.
    for (bool infill : {false,true})
        for (auto road : streets)
            for (float side : {-1.f,1.f}) buildFrontage(*road,side,infill,place);

    markCorners(city,occupied,reach);

    // Publish landmarks first, then stable parcel IDs within each owner cell.
    auto key=[](const Lot& lot) {
        int cell=cellKey(cellCoord(lot.base.x),cellCoord(lot.base.y));
        return std::tuple{lot.landmark==Landmark::None,lot.landmark,cell,lot.seed};
    };
    std::sort(city.lots.begin(),city.lots.end(),[&](const Lot& a,const Lot& b){ return key(a)<key(b); });
}

// Street hardware is indexed by its generator's cell, sometimes a long way
// from the object. Bucket the actual extents once for the five packing passes.
class YardIndex {
    struct Reservation {
        V2 center,front,size;
        float gap,bottom;
        bool buildingsOnly;
    };
    static constexpr float shopProjection=3.2f;
    static constexpr int pitch=16, columns=6400/pitch, rows=5408/pitch;
    std::vector<std::vector<int>> buckets{columns*rows};
    std::vector<Reservation> occupied;

    static bool visit(V2 center,V2 front,V2 size,float gap,auto visitBucket) {
        V2 x=front*(size.x*.5f),y=right(front)*(size.y*.5f);
        float dx=std::abs(x.x)+std::abs(y.x)+gap,dy=std::abs(x.y)+std::abs(y.y)+gap;
        int left=std::max(0,int((center.x-dx+3200)/pitch));
        int rightmost=std::min(columns-1,int((center.x+dx+3200)/pitch));
        int top=std::max(0,int((center.y-dy+2704)/pitch));
        int bottom=std::min(rows-1,int((center.y+dy+2704)/pitch));
        for (int j=top;j<=bottom;++j)
            for (int i=left;i<=rightmost;++i)
                if (visitBucket(j*columns+i)) return true;
        return false;
    }

public:
    void add(const Footprint& box,float gap,bool buildingsOnly=false) {
        V2 center=box.base.xy(),front=dir(box.yaw);
        int id=int(occupied.size());
        // Expand the candidate in its own axes, including a millimetre
        // for rounding near a shared edge at world scale.
        gap+=.001f;
        occupied.push_back({center,front,box.size,gap,box.base.z,buildingsOnly});
        visit(center,front,box.size,gap*std::sqrt(2.f),[&](int bucket) {
            buckets[bucket].push_back(id);
            return false;
        });
    }

    bool blocked(V2 center,V2 front,V2 size,float top,bool building=false) const {
        return visit(center,front,size,0,[&](int bucket) {
            for (int id:buckets[bucket]) {
                const auto& item=occupied[id];
                if (item.bottom>top || (item.buildingsOnly && !building)) continue;
                V2 padded=size+V2{2*item.gap,2*item.gap};
                if (parcelsOverlap(item.center-center,front,padded,item.front,item.size,0)) return true;
            }
            return false;
        });
    }

    void building(const Lot& lot) {
        // Include the shop steps, awnings and side returns in the reservation.
        Footprint box=lot;
        box.base+=V3{dir(lot.yaw)*(shopProjection*.5f),0};
        box.size.x+=shopProjection;
        add(box,lot.use==Lot::Use::Infill ? 1.5f : 1.35f);
        if (lot.landmark!=Landmark::None) add(lot,10.12f);
        if (lot.zone==Zone::Helix) add(lot,12.12f,true);
    }

    explicit YardIndex(const City& city) {
        std::vector<Footprint> courts;
        reserveForecourts(city,courts);
        for (const Footprint& box:courts) add(box,shopProjection);
    }

    void reserveYards(const City& city) {
        std::size_t count=city.lots.size();
        for (const auto& [key,cell]:city.cells) count+=cell.fixtures.size()+cell.towers.size();
        occupied.reserve(count+10000);
        for (const Lot& lot:city.lots) building(lot);
        for (const auto& [key,cell]:city.cells) {
            for (const Lot& tower:cell.towers) add(tower,1.35f);
            for (const Footprint& fixture:cell.fixtures) add(fixture,.85f);
        }
        std::vector<Footprint> reserved;
        reserveWalks(city,reserved);
        // A new wall must also clear the extra frontage margin used by
        // pedestrians when checking whether a whole walk is still viable.
        for (const Footprint& box:reserved) add(box,1.f);
        reserved.clear();
        reserveCrossings(city,reserved);
        for (const Footprint& box:reserved) add(box,.12f);
        for (const StorySite& site:stories()) add({site.p,{22,22}},.12f);
        add({city.garage.p,{160,145}},.12f);
    }
};

void buildLots(City& city) {
    // Use the collision generators before siting frontages. The scratch cell
    // keeps these reservations separate from the final driveable layout.
    YardIndex reserved(city);
    Tile plan;
    Cell layout;
    plan.mesh.layout=&layout;
    auto elevated=[&](Span span) { return city.roads[span.road].deck==Deck::Viaduct; };
    for (const auto& [key,cell]:city.cells) {
        // Include pole bases and shafts, even when owned by a nearby span.
        layout.fixtures.clear();
        streetFurniture(plan,city,cell,0);
        for (const Footprint& box:layout.fixtures) reserved.add(box,.85f);
        if (std::none_of(cell.spans.begin(),cell.spans.end(),elevated)) continue;
        layout.fixtures.clear();
        structureGeometry(plan,city,cell,0);
        // Keep the projecting shop fronts and corner canopies clear of the
        // full plinth, both shafts and any transverse ties between them.
        for (const Footprint& box:layout.fixtures) reserved.add(box,4.5f);
    }
    placeLots(city,reserved);
}

// Keep the original allocation boundary stable for existing yards.
static bool beyondYardGrid(V2 p,float extent=0) {
    return std::abs(p.x)+extent>=2816 || p.y-extent< -1184;
}

static bool yardGrade(const City& city,const Lot& lot,V2 front,bool perimeter=false) {
    // Include all four edges and sample at most two metres apart on the
    // actual drive surface. Reject cut banks and the hillside above the quay.
    V2 half=lot.size*.5f;
    int nx=int(std::ceil(half.x)),ny=int(std::ceil(half.y));
    float low=city.landHeight(lot.base.xy()),high=low;
    bool outside=false;
    float relief=lot.use==Lot::Use::Infill ? .28f : .5f;
    for (int i=0;i<=nx;++i) for (int j=0;j<=ny;++j) {
        V2 p=lot.base.xy()+front*(lot.size.x*i/nx-half.x)+right(front)*(lot.size.y*j/ny-half.y);
        if (p.y>CityEdge-10) return false;
        if (beyondYardGrid(p)) {
            // Follow the start of the woodland blend on the valley floor.
            if (!perimeter || p.y< -1190 || (std::abs(p.x)>2820 && p.y< -480)) return false;
            outside=true;
        }
        V2 slope;
        float z=city.landHeight(p,&slope);
        if (perimeter && z!=Shelf) return false;
        if (z<=5.71f || std::abs(z-Shelf-districtRise(p))>=.11f || len2(slope)>.045f*.045f) return false;
        low=std::min(low,z);
        high=std::max(high,z);
        if (high-low>relief) return false;
    }
    return outside==perimeter;
}

static bool yardClearOfStreets(const City& city,const Lot& lot,V2 front,float reach,const Road* entrance=nullptr) {
    V2 p=lot.base.xy();
    float search=reach+.5f*len(lot.size);
    for (int y=cellCoord(p.y-search);y<=cellCoord(p.y+search);++y) {
        for (int x=cellCoord(p.x-search);x<=cellCoord(p.x+search);++x) {
            auto cell=city.cells.find(cellKey(x,y));
            if (cell!=city.cells.end() && !clearOfStreet(city,cell->second,lot,front,entrance)) return false;
        }
    }
    return true;
}

static bool yardAllowed(Lot::Use use,V2 p,Zone zone,std::uint32_t group) {
    if (zone==Zone::Highbank) return false;
    switch (use) {
    case Lot::Use::Infill:
        return zone!=Zone::Helix && zone!=Zone::Breakwater &&
            group%100<(zone==Zone::Kiln ? 36u : 67u) && !nearLandmark(p);
    case Lot::Use::Loading:
        return (zone==Zone::Kiln || zone==Zone::Breakwater || zone==Zone::WestQuay) && group%7!=4;
    case Lot::Use::Parking: return zone!=Zone::Lantern && group%4!=2;
    case Lot::Use::Court: case Lot::Use::Alley: return true;
    case Lot::Use::Building: return false;
    }
    return false;
}

static constexpr V2 infillSize{18,15};
static constexpr float alleyWidth=4.4f;

static float infillHeight(const Lot& lot) {
    return 10.f+.5f*(lot.seed%5);
}

static void addInfill(City& city,Cell& owner,YardIndex& index,const Lot& lot) {
    index.building(lot);
    owner.lots.push_back(int(city.lots.size()));
    city.lots.push_back(lot);
}

// A second street must close the block. Do not build out from the
// seaward side of the quay or the outside of a bend.
static bool insideBlock(const City& city,V2 start,V2 inward) {
    Lot strip{{{start+inward*180,0},{240,24}}};
    // Include span midpoints beyond the two long edges of the strip.
    V2 half=strip.size*.5f;
    V2 extent{std::abs(inward.x)*half.x+half.y+8,std::abs(inward.y)*half.x+half.y+8};
    V2 lo=strip.base.xy()-extent,hi=strip.base.xy()+extent;
    for (int y=cellCoord(lo.y);y<=cellCoord(hi.y);++y) {
        for (int x=cellCoord(lo.x);x<=cellCoord(hi.x);++x) {
            auto cell=city.cells.find(cellKey(x,y));
            if (cell==city.cells.end()) continue;
            for (Span span:cell->second.spans) {
                const Road& road=city.roads[span.road];
                if (road.deck!=Deck::Ground || city.branch(road) ||
                    (road.kind!=Street::Local && road.kind!=Street::Avenue)) continue;
                V2 a=road.path[span.segment].xy(),b=road.path[span.segment+1].xy();
                if (std::abs(dot(unit(b-a),inward))<.4f && cutsLot(strip,inward,a,b,0)) return true;
            }
        }
    }
    return false;
}

// Face the wings across a service lane, never across its end. Both the
// walk up to the doors and the full 4.4 m passage must stay level and dry.
static bool placeWing(City& city,YardIndex& index,float reach,const Lot& mouth,Lot lot) {
    const V2 inward=-dir(mouth.yaw),front=dir(lot.yaw);
    const V2 end=mouth.base.xy()+inward*(mouth.size.x*.5f);
    constexpr float setback=7.5f, yardGap=1.51f;
    // Cover the distance from the lane edge to the shop, including steps
    // and awnings, and leave two metres around the remaining walls.
    // Stop the occupancy query a centimetre short of our lane reservation.
    constexpr float apron=setback-alleyWidth*.5f, query=apron-.01f;
    for (float along=13.5f;along<=67.5f;along+=9) {
        V2 p=end+inward*(along+lot.size.y*.5f)-front*(setback+lot.size.x*.5f);
        lot.base={p,terrainAt(p)};
        if (nearLandmark(p) || index.blocked(p+front*((query-2)*.5f),front,
                lot.size+V2{query+2,4},clearanceTop(lot),true)) continue;
        if (!dryFootprint(lot,front) || !preservesViews(lot,front,city.garage.p.xy())) continue;
        Lot envelope=lot;
        frameExchange(envelope,front);
        if (envelope.height<lot.height) continue;
        // Leave the outer ring for street frontages. Keep additional
        // headroom below elevated roads for projections and roof plant.
        envelope.height=std::max(lot.height,infillTop)+roofGap;
        envelope.size+=V2{28,28};
        if (!yardClearOfStreets(city,envelope,front,reach)) continue;

        float length=along+lot.size.y;
        Lot lane{{{end+inward*(length*.5f),mouth.base.z},{length,alleyWidth},mouth.yaw},lot.zone};
        // Exclude the mouth's own reservation only from the occupancy query.
        if (index.blocked(lane.base.xy()+inward*(yardGap*.5f),inward,
                          {length-yardGap,alleyWidth},clearanceTop(lane))) break;
        if (!dryFootprint(lane,inward) || !yardClearOfStreets(city,lane,inward,reach) ||
            !yardGrade(city,lane,inward)) break;
        Lot landing=lot;
        landing.base+=V3{front*(apron*.5f),0};
        landing.size.x+=apron;
        if (!levelSite(lot,front) || !yardGrade(city,lot,front) || !yardGrade(city,landing,front)) continue;
        index.add(lane,0,true);
        Cell& owner=city.cells.at(cellKey(cellCoord(p.x),cellCoord(p.y)));
        addInfill(city,owner,index,lot);
        return true;
    }
    return false;
}

static void innerLots(City& city,YardIndex& index,float reach) {
    std::vector<const Lot*> mouths;
    Tile plan;
    Cell peaks;
    plan.mesh.layout=&peaks;
    for (const auto& [key,cell]:city.cells) {
        for (const Lot& yard:cell.yards) {
            if (yard.use!=Lot::Use::Alley && yard.use!=Lot::Use::Court) continue;
            mouths.push_back(&yard);
            // Preserve the run out of every alley even if a neighbouring
            // entrance gets its buildings first.
            float run=yard.use==Lot::Use::Alley ? 108.f : 24.f;
            V2 center=yard.base.xy()-dir(yard.yaw)*(.5f*(yard.size.x+run));
            index.add({{center,yard.base.z},{run,alleyWidth},yard.yaw},0,true);
        }
        // With no background towers in this cell the skyline generator
        // yields only the named peaks. Allow for their inset ground floors,
        // projecting upper works and eight-metre service apron.
        peaks.x=cell.x;
        peaks.y=cell.y;
        peaks.fixtures.clear();
        skylineGeometry(plan,city,peaks,0);
        for (const Footprint& f:peaks.fixtures) index.add(f,24,true);
    }
    auto order=[](const Lot* lot) {
        return std::tuple{lot->use!=Lot::Use::Alley,lot->base.y,lot->base.x};
    };
    std::sort(mouths.begin(),mouths.end(),[&](auto a,auto b){return order(a)<order(b);});
    for (const Lot* mouth:mouths) {
        V2 inward=-dir(mouth->yaw);
        if (!insideBlock(city,mouth->base.xy(),inward)) continue;
        for (float side:{-1.f,1.f}) {
            auto seed=mixBits(mouth->seed^(side<0 ? 0x1be43267u : 0x34ed62b1u));
            Lot lot=streetLot(mouth->base.xy(),seed,0,0,true);
            lot.use=Lot::Use::Infill;
            lot.yaw=heading(right(inward)*side);
            // Match the office podium in Crown, use low passenger halls
            // on the quay and give the market a four-bay rear frontage.
            if (lot.zone==Zone::Crown) lot.height=11.6f;
            if (lot.zone==Zone::WestQuay) lot.height=mouth->use==Lot::Use::Court ? 7.2f : 10.8f;
            if (lot.zone==Zone::Lantern) {
                lot.size.y=12;
                lot.height=std::min(lot.height,17.7f);
            }
            if (placeWing(city,index,reach,*mouth,lot)) continue;
            if (lot.zone==Zone::Lantern || lot.zone==Zone::Helix || lot.zone==Zone::Breakwater) continue;
            lot.size=infillSize;
            lot.height=infillHeight(lot);
            placeWing(city,index,reach,*mouth,lot);
        }
    }
}

void buildYards(City& city) {
    YardIndex index(city);
    index.reserveYards(city);
    const float reach=spanSearchRadius(city)+.2f;
    auto pack=[&](Lot::Use use,V2 size,float entryWidth,bool perimeter=false) {
        const bool infill=use==Lot::Use::Infill;
        const V2 half=size*.5f;
        // Allow for projecting steps at shop entrances. The narrower alley
        // mouths also need a finer search between existing curb fixtures.
        const float steps=infill ? 2.2f : 0.f;
        const float stride=use==Lot::Use::Alley ? 1.f : 2.f;
        // Break up long ranks of parked cars with space for a planted court.
        const float spacing=use==Lot::Use::Parking ? 32.f : size.y+2;
        for (Road& road:city.roads) {
            if (road.deck!=Deck::Ground || city.branch(road) ||
                (road.kind!=Street::Local && road.kind!=Street::Avenue)) continue;
            float begin=std::max(16.f,junctionSetback(city,road,road.a)+5)+half.y;
            float end=road.length()-std::max(16.f,junctionSetback(city,road,road.b)+5)-half.y;
            if (begin>end) continue;
            float setback=streetReserve(road)+1.8f;
            float apron=setback-road.halfWidth;
            if (perimeter) {
                const float extent=setback+half.x+len(half);
                if (std::none_of(road.path.begin(),road.path.end(),[&](V3 p) {
                    return beyondYardGrid(p.xy(),extent);
                })) continue;
            }
            for (float side:{-1.f,1.f}) {
                if (road.name=="Tidemark Drive" && side>0) continue;
                const auto block=blockSeed(road,side);
                for (float s=begin;s<=end;s+=stride) {
                    V2 front=right(unit(road.tangent(s).xy()))*(-side);
                    V2 p=road.at(s).xy()-front*(setback+half.x);
                    Zone zone=zoneAt(p);
                    if (!yardAllowed(use,p,zone,mixBits(block^unsigned(s/29)))) continue;
                    Lot lot{{{p,terrainAt(p)},size,heading(front)},zone};
                    lot.use=use;
                    const float top=clearanceTop(lot);
                    if (index.blocked(p+front*(steps*.5f),front,size+V2{steps,0},top,infill)) continue;
                    V2 access=p+front*(half.x+apron*.5f);
                    Lot entry{{{access,lot.base.z},{apron,entryWidth}}};
                    if (entryWidth && index.blocked(access,front,entry.size,top)) continue;
                    if (!dryFootprint(lot,front) || !preservesViews(lot,front,city.garage.p.xy())) continue;
                    if (!yardClearOfStreets(city,lot,front,reach)) continue;
                    if (entryWidth && !yardClearOfStreets(city,entry,front,reach,&road)) continue;
                    if (!yardGrade(city,lot,front,perimeter)) continue;
                    if (perimeter) {
                        // Check a truck lane along either side, past the back
                        // of the deepest Kiln sheds. Leave 2 m by the new yard.
                        constexpr V2 lane{96,4};
                        auto passage=[&](float sign) {
                            V2 center=p+front*(half.x+apron-lane.x*.5f)
                                +right(front)*(sign*(half.y+2+lane.y*.5f));
                            return !index.blocked(center,front,lane,top);
                        };
                        if (!passage(-1) && !passage(1)) continue;
                    }
                    lot.seed=mixBits(block^mixBits(unsigned(std::lround(s*10)))^unsigned(use));
                    Cell& owner=city.cells.at(cellKey(cellCoord(p.x),cellCoord(p.y)));
                    if (infill) {
                        const float roof=infillHeight(lot);
                        lot.height=roof;
                        frameExchange(lot,front);
                        if (lot.height<roof || !levelSite(lot,front)) continue;
                        addInfill(city,owner,index,lot);
                    } else {
                        lot.base.z=city.landHeight(p);
                        owner.yards.push_back(lot);
                        // Leave a truck length between service strips on the long coast bends.
                        index.add(lot,perimeter ? 12.f : 1.5f);
                        if (entryWidth) {
                            entry.yaw=lot.yaw;
                            index.add(entry,.12f);
                            if (acceptsDriveway(city,road,s,side,entryWidth))
                                road.driveways.push_back({s,side,entryWidth});
                        }
                    }
                    s+=spacing-stride;
                }
            }
        }
    };
    // Claim broad frontage first. Small courts and alleys can still fit
    // between adjacent walls or alongside the mouth of a service drive.
    pack(Lot::Use::Infill,infillSize,0);
    // Reserve the original yards before furnishing the paved coast and
    // northern fringe. Keep the new sites open under the skyline.
    for (bool perimeter:{false,true}) {
        pack(Lot::Use::Loading,{16,12},5.3f,perimeter);
        pack(Lot::Use::Parking,{12,15},5.3f,perimeter);
        pack(Lot::Use::Court,{7,11},0,perimeter);
        pack(Lot::Use::Alley,{13,alleyWidth},4,perimeter);
    }
    innerLots(city,index,reach);
}
} // namespace night

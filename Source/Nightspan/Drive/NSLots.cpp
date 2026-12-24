#include "NSWorld.h"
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

static bool lotsConflict(const Lot& a,V2 front,const Lot& b) {
    V2 other=dir(b.yaw), offset=b.base.xy()-a.base.xy();
    float gap=1;
    if (a.zone==Zone::Helix || b.zone==Zone::Helix) gap=12;
    if (b.landmark!=Landmark::None) gap=std::max(gap,7.f);
    float c=std::abs(dot(front,other)), s=std::abs(cross(front,other));
    auto separated=[&](V2 axis,V2 size,V2 neighbor) {
        return std::abs(dot(offset,axis)) >= (size.x+c*neighbor.x+s*neighbor.y)*.5f+gap
            || std::abs(cross(axis,offset)) >= (size.y+c*neighbor.y+s*neighbor.x)*.5f+gap;
    };
    return !separated(front,a.size,b.size) && !separated(other,b.size,a.size);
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

static bool clearOfStreet(const City& city,const Cell& cell,const Lot& lot,V2 front) {
    for (Span span : cell.spans) {
        const Road& road=city.roads[span.road];
        float clearance=streetReserve(road);
        // The relay house occupies the uphill shoulder of the straight at
        // P.View. Keep the full inside-bend sight reserve on the rest of the pass.
        if (lot.landmark==Landmark::Beacon && road.kind==Street::Ridge)
            clearance=road.halfWidth+8;
        if (cutsLot(lot,front,road.path[span.segment].xy(),road.path[span.segment+1].xy(),clearance))
            return false;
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
            || len(p-ferrySite)<260 || len(p-stationSite)<150 || len(p-orbitSite)<140
            || len(p-craneSite)<265)) continue;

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

void buildLots(City& city) {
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
} // namespace night

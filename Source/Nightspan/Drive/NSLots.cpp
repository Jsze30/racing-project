#include "NSPlanting.h"
#include "NSGame.h"
#include "NSPlaces.h"
#include "NSSpeedway.h"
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
    if (b.landmark!=Landmark::None && b.landmark!=Landmark::Garage && a.landmark!=Landmark::Garage) gap=std::max(gap,7.f);
    return parcelsOverlap(b.base.xy()-a.base.xy(),front,a.size,dir(b.yaw),b.size,gap);
}

static bool dryFootprint(const Lot& lot,V2 front,V2 edge={3200,2700}) {
    V2 center=lot.base.xy();
    if (waterAt(center) || zoneAt(center)!=lot.zone) return false;
    // Check the complete perimeter with a dry strip wide enough to catch
    // re-entrant quay corners even between successive samples.
    V2 side=right(front);
    V2 x=front*(lot.size.x*.5f+3), y=side*(lot.size.y*.5f+3);
    auto dryEdge=[edge](V2 middle,V2 half) {
        int steps=static_cast<int>(std::ceil(len(half)/2));
        for (int i=0;i<=steps;++i) {
            V2 p=middle+half*(2.f*i/steps-1);
            if (std::abs(p.x)>edge.x || std::abs(p.y)>edge.y || waterAt(p)) return false;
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
    if (lot.beneath) return lot.base.z+lot.height+.6f;
    return lot.base.z+(lot.use==Lot::Use::Works ? lot.height : std::max(lot.height,infillTop))+roofGap;
}

// Set by hand, see civicSites.
static bool civic(const Lot& lot) {
    return lot.use==Lot::Use::Court && lot.variant>=std::uint8_t(places::Kind::Fuel) && !lot.beneath;
}

static bool clearOfStreet(const City& city,const Cell& cell,const Lot& lot,V2 front,const Road* entrance=nullptr) {
    const float size=len(lot.size);
    for (Span span : cell.spans) {
        const Road& road=city.roads[span.road];
        if (&road==entrance) continue;
        // Trees grow on the hill above a tunnel.
        if (road.deck==Deck::Tunnel && lot.use==Lot::Use::Green && lot.base.z>road.path[span.segment].z+20) continue;
        // Public places stand on twelve metres of lining and soil, as the houses of a block do.
        if (road.deck==Deck::Tunnel && civic(lot) && lot.base.z>std::max(road.path[span.segment].z,road.path[span.segment+1].z)+12) continue;
        // Most spans of a cell are out of reach of any test below.
        const V2 from=road.path[span.segment].xy(),to=road.path[span.segment+1].xy();
        const float reach=streetReserve(road)*std::sqrt(2.f)+.5f*(road.arc[span.segment+1]-road.arc[span.segment]+size)+1;
        if (len2((from+to)*.5f-lot.base.xy())>reach*reach) continue;
        if ((road.deck==Deck::Viaduct || (road.deck==Deck::HighBridge && lot.beneath)) && lot.landmark==Landmark::None) {
            // Bound the entire banked span, including portal beams and braces.
            const float low=std::min(road.path[span.segment].z,road.path[span.segment+1].z);
            const float soffit=low-(lot.beneath ? .9f+road.girder(low) : .5f+5.5f);
            if (clearanceTop(lot)<=soffit) continue;
        }
        float clearance=streetReserve(road);
        // The relay house occupies the uphill shoulder of the straight at
        // P.View. Keep the full inside-bend sight reserve on the rest of the pass.
        if (lot.landmark==Landmark::Beacon && road.kind==Street::Ridge)
            clearance=road.halfWidth+8;
        // A garage opens onto its street and stands close to it.
        if (lot.landmark==Landmark::Garage) clearance=road.halfWidth+4;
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

    for (const Garage& garage:Garages) place(garage.lot());
    // The rest of the shed behind the one on the Kiln's coast road.
    place(Lot{{{2483.5f,2253.3f,0},{34.8f,39},-south,19},Zone::Kiln,Landmark::None,0xd38672cfu});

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
        if (lot.landmark!=Landmark::Garage && (!dryFootprint(lot,front) || !levelSite(lot,front))) return;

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

// The walls and lamps of a deep tunnel are in nobody's way on the ground.
static bool sunken(const Footprint& fixture) {
    return fixture.base.z+fixture.height<terrainAt(fixture.base.xy())-4;
}

// Cut the kerbs before lamps and loading rails take their places on the walk.
void stuntParkKerbs(City& city) {
    for (const StuntPark& park:StuntParks) {
        const Hit street=city.sample({park.entrance,6},park.road);
        if (street.road!=park.road) continue;
        Road& road=city.roads[park.road];
        const float side=cross(street.tangent.xy(),park.center-park.entrance)>0 ? 1.f : -1.f;
        // A grate can sit just inside the mouth. Keep the centre line between the wings.
        for (float width:{21.f,17.f,13.f,10.f}) {
            bool cut=false;
            for (float shift:{0.f,3.25f,-3.25f}) {
                if (!acceptsDriveway(city,road,street.s+shift,side,width)) continue;
                road.driveways.push_back({street.s+shift,side,width});
                cut=true;
                break;
            }
            if (cut) break;
        }
    }
}

// Street hardware is indexed by its generator's cell, sometimes a long way
// from the object. Bucket the actual extents once for the five packing passes.
class YardIndex {
    struct Reservation {
        V2 center,front,size;
        float gap,bottom,top;
        bool buildingsOnly;
    };
    static constexpr float shopProjection=3.2f;
    static constexpr int pitch=16, columns=7936/pitch, rows=7184/pitch; // The last cells reach past the edge of the city and its islands.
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
        occupied.push_back({center,front,box.size,gap,box.base.z,box.base.z+box.height,buildingsOnly});
        visit(center,front,box.size,gap*std::sqrt(2.f),[&](int bucket) {
            buckets[bucket].push_back(id);
            return false;
        });
    }

    // New planting may close in around a tree or a post that already stands, and grow over the
    // lining of a tunnel twelve metres and more below its roots.
    bool blocked(V2 center,V2 front,V2 size,float top,bool building=false,bool planting=false) const {
        return visit(center,front,size,0,[&](int bucket) {
            for (int id:buckets[bucket]) {
                const auto& item=occupied[id];
                if (item.bottom>top || (item.buildingsOnly && !building)) continue;
                if (planting && (std::max(item.size.x,item.size.y)<1.3f || item.top<top-30)) continue;
                V2 padded=size+V2{2*item.gap,2*item.gap};
                if (parcelsOverlap(item.center-center,front,padded,item.front,item.size,0)) return true;
            }
            return false;
        });
    }

    // Every reservation that may touch a site, grown by its own clearance.
    void each(V2 center,V2 front,V2 size,auto visitItem) const {
        std::vector<int> near;
        visit(center,front,size,0,[&](int bucket) {
            near.insert(near.end(),buckets[bucket].begin(),buckets[bucket].end());
            return false;
        });
        std::sort(near.begin(),near.end());
        near.erase(std::unique(near.begin(),near.end()),near.end());
        for (int id:near) {
            const auto& item=occupied[id];
            visitItem(item.center,item.front,item.size+V2{2*item.gap,2*item.gap},item.bottom,item.buildingsOnly);
        }
    }

    void building(const Lot& lot) {
        // Include the shop steps, awnings and side returns in the reservation.
        Footprint box=lot;
        box.base+=V3{dir(lot.yaw)*(shopProjection*.5f),0};
        box.size.x+=shopProjection;
        add(box,lot.use==Lot::Use::Infill ? 1.5f : 1.35f);
        if (lot.landmark!=Landmark::None && lot.landmark!=Landmark::Garage) add(lot,10.12f);
        if (lot.zone==Zone::Helix) add(lot,12.12f,true);
    }

    explicit YardIndex(const City& city) {
        std::vector<Footprint> courts;
        reserveForecourts(city,courts);
        for (const Footprint& box:courts) add(box,shopProjection);
        for (const Garage& garage:Garages) {
            const Hit street=city.sample(garage.pad.p,garage.pad.road);
            const float reach=street.distance+Garage::door;
            add({garage.pad.p+V3{dir(garage.pad.yaw)*(Garage::door-.5f*reach),0},{reach,Garage::opening.x},garage.pad.yaw},shopProjection);
        }
        for (const StuntPark& park:StuntParks) {
            // A reservation on the ground alone can still grow trees on the high decks.
            add({{park.center,Shelf},park.half*2,0,StuntPark::NetWall+StuntPark::NetVault},shopProjection);
            // The gate is wider than the kerb cut. Keep projecting shop fronts clear of its posts.
            const V2 edge{park.center.x+park.half.x,park.entrance.y};
            add({{(edge+park.entrance)*.5f,Shelf},{park.entrance.x-edge.x,2*StuntPark::EntranceHalfWidth}},shopProjection);
        }
        // Keep the street turn and launch lane clear before placing storefronts.
        for (const Jump& jump:Jumps) {
            const auto keep=[&](V2 a,V2 b,float width) {add({{(a+b)*.5f,Shelf},{len(b-a),width},heading(b-a)},shopProjection);};
            keep(jump.entrance,jump.start().xy(),10);
            keep(jump.start().xy(),jump.at(jump.length).xy(),jump.width+1.2f);
        }
    }

    void reserveYards(const City& city) {
        std::size_t count=city.lots.size();
        for (const auto& [key,cell]:city.cells) count+=cell.fixtures.size()+cell.towers.size();
        occupied.reserve(count+10000);
        for (const Lot& lot:city.lots) building(lot);
        for (const auto& [key,cell]:city.cells) {
            for (const Lot& tower:cell.towers) add(tower,1.35f);
            for (const Footprint& fixture:cell.fixtures) if (!sunken(fixture)) add(fixture,.85f);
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

    void reservePeaks(const City& city) {
        Tile plan;
        Cell peaks;
        plan.mesh.layout=&peaks;
        for (const auto& [key,cell]:city.cells) {
            // With no background towers in this cell the skyline generator
            // yields only the named peaks. Allow for their inset ground floors,
            // projecting upper works and eight-metre service apron.
            peaks.x=cell.x;
            peaks.y=cell.y;
            peaks.fixtures.clear();
            skylineGeometry(plan,city,peaks,0);
            for (const Footprint& f:peaks.fixtures) add(f,24,true);
        }
    }
};

static bool yardClearOfStreets(const City& city,const Lot& lot,V2 front,float reach,const Road* entrance=nullptr);

// Schools, fuel and other places set by hand keep their land before any street wall is built.
bool places::fits(const City& city,Lot& lot) {
    const V2 front=dir(lot.yaw);
    const float height=lot.height;
    lot.base.z=terrainAt(lot.base.xy());
    frameExchange(lot,front);
    return lot.height==height && preservesViews(lot,front,city.garage.p.xy()) && dryFootprint(lot,front) && levelSite(lot,front) &&
        yardClearOfStreets(city,lot,front,spanSearchRadius(city)+.2f);
}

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
    city.civic=places::civicSites();
    std::erase_if(city.civic,[&](Lot& lot) {return !places::fits(city,lot);});
    for (const Lot& lot:city.civic) reserved.add(lot,4.2f); // Room for a shop front and its awning.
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

static bool yardClearOfStreets(const City& city,const Lot& lot,V2 front,float reach,const Road* entrance) {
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
    case Lot::Use::Building: case Lot::Use::Green: case Lot::Use::Works: case Lot::Use::Streetside: return false;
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
    index.reservePeaks(city);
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

void places::kerbs(City& city) {
    for (const Lot& lot:city.civic) for (V2 mouth:mouths(static_cast<Kind>(lot.variant),lot.size*.5f,turnOf(lot))) {
        const Hit street=city.sample(pose({lot.base.xy(),6},lot.yaw).point({lot.size.x*.5f,mouth.x,0}));
        if (!street.valid()) continue;
        Road& road=city.roads[street.road];
        const float side=street.offset>0 ? 1.f : -1.f;
        if (acceptsDriveway(city,road,street.s,side,mouth.y)) road.driveways.push_back({street.s,side,mouth.y});
    }
}

void buildYards(City& city) {
    YardIndex index(city);
    index.reserveYards(city);
    const float reach=spanSearchRadius(city)+.2f;
    for (Lot lot:city.civic) {
        const V2 p=lot.base.xy();
        lot.base.z=city.landHeight(p);
        city.cells.at(cellKey(cellCoord(p.x),cellCoord(p.y))).yards.push_back(lot);
        index.add(lot,1.5f);
        for (V2 mouth:places::mouths(static_cast<places::Kind>(lot.variant),lot.size*.5f,places::turnOf(lot))) {
            const V3 edge=pose(lot.base,lot.yaw).point({lot.size.x*.5f,mouth.x,0});
            const Hit street=city.sample(edge);
            if (!street.valid()) continue;
            const float room=street.distance-street.halfWidth;
            index.add({{edge.xy()+dir(lot.yaw)*(room*.5f),lot.base.z},{room,mouth.y},lot.yaw},.12f);
        }
    }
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

// The ground inside one closed block, in whole metres along its streets. It only
// proposes sites. Each of them still passes the exact checks used above.
class BlockGrid {
public:
    enum Layer { Shut, Kept, Low, Wall, Layers, Out=Layers };
    struct Box { int x0,y0,x1,y1; };
    V2 origin,axis{1,0};
    int w=0,h=0;

    explicit BlockGrid(std::span<const V2> outline) {
        float longest=0;
        V2 a=outline.back(),lo{1e9f,1e9f},hi{-1e9f,-1e9f};
        for (V2 b:outline) {
            if (len2(b-a)>longest) {
                longest=len2(b-a);
                axis=unit(b-a);
            }
            a=b;
        }
        if (std::abs(axis.x)<std::abs(axis.y)) axis={axis.y,-axis.x};
        if (axis.x<0) axis=-axis;
        std::vector<V2> shape;
        for (V2 p:outline) {
            const V2 q=shape.emplace_back(local(p));
            lo={std::min(lo.x,q.x),std::min(lo.y,q.y)};
            hi={std::max(hi.x,q.x),std::max(hi.y,q.y)};
        }
        origin=world(lo);
        w=int(std::ceil(hi.x-lo.x));
        h=int(std::ceil(hi.y-lo.y));
        cells.assign(std::size_t(w*h),1<<Shut|1<<Out);
        std::vector<float> cuts;
        for (int y=0;y<h;++y) {
            cuts.clear();
            const float row=lo.y+y+.5f;
            V2 p=shape.back();
            for (V2 q:shape) {
                if ((p.y<=row)!=(q.y<=row)) cuts.push_back(p.x+(q.x-p.x)*(row-p.y)/(q.y-p.y)-lo.x);
                p=q;
            }
            std::sort(cuts.begin(),cuts.end());
            for (std::size_t i=1;i<cuts.size();i+=2)
                for (int x=int(std::ceil(cuts[i-1]));x<int(cuts[i]);++x) cells[std::size_t(y*w+x)]=0;
        }
    }

    V2 world(V2 p) const { return origin+axis*p.x+right(axis)*p.y; }
    V2 local(V2 p) const { return {dot(p-origin,axis),cross(axis,p-origin)}; }
    bool has(int x,int y,Layer layer) const { return cells[std::size_t(y*w+x)]>>layer&1; }
    bool outside(int x,int y) const { return x<0 || y<0 || x>=w || y>=h || has(x,y,Out); }

    // Cover every cell that a convex shape in grid coordinates touches.
    void mark(Layer layer,std::span<const V2> shape) {
        float top=1e9f,bottom=-1e9f;
        for (V2 p:shape) {
            top=std::min(top,p.y);
            bottom=std::max(bottom,p.y);
        }
        for (int y=std::max(0,int(std::floor(top)));y<std::min(float(h),bottom);++y) {
            float left=1e9f,rightmost=-1e9f;
            V2 a=shape.back();
            for (V2 b:shape) {
                const V2 p=a.y<b.y ? a : b,q=a.y<b.y ? b : a;
                a=b;
                if (q.y<y || p.y>y+1) continue;
                for (float v:{float(y),y+1.f}) {
                    const float t=q.y>p.y ? sat((v-p.y)/(q.y-p.y)) : v>y ? 1.f : 0.f;
                    left=std::min(left,lerp(p.x,q.x,t));
                    rightmost=std::max(rightmost,lerp(p.x,q.x,t));
                }
            }
            for (int x=std::max(0,int(std::floor(left)));x<std::min(float(w),rightmost);++x)
                cells[std::size_t(y*w+x)]|=std::uint8_t(1<<layer);
        }
    }

    void mark(Layer layer,V2 center,V2 front,V2 size) {
        const V2 p=local(center),f{dot(front,axis),cross(axis,front)};
        const V2 x=f*(size.x*.5f),y=right(f)*(size.y*.5f);
        const std::array shape{p-x-y,p+x-y,p+x+y,p-x+y};
        mark(layer,shape);
    }

    void total() {
        for (int layer=0;layer<Layers;++layer) {
            auto& sum=sums[std::size_t(layer)];
            sum.assign(std::size_t((w+1)*(h+1)),0);
            for (int y=0;y<h;++y) {
                int row=0;
                for (int x=0;x<w;++x) {
                    row+=has(x,y,Layer(layer));
                    sum[std::size_t((y+1)*(w+1)+x+1)]=sum[std::size_t(y*(w+1)+x+1)]+row;
                }
            }
        }
    }

    bool clear(Layer layer,Box b) const {
        const int x0=std::max(b.x0,0),y0=std::max(b.y0,0),x1=std::min(b.x1,w),y1=std::min(b.y1,h);
        // Beyond the block there is only the street, so nothing solid but no site either.
        if (layer!=Wall && (x0!=b.x0 || y0!=b.y0 || x1!=b.x1 || y1!=b.y1)) return false;
        if (x0>=x1 || y0>=y1) return true;
        const auto& sum=sums[std::size_t(layer)];
        const auto at=[&](int x,int y) { return sum[std::size_t(y*(w+1)+x)]; };
        return at(x1,y1)-at(x0,y1)-at(x1,y0)+at(x0,y0)==0;
    }

private:
    std::vector<std::uint8_t> cells;
    std::array<std::vector<int>,Layers> sums;
};

// How a district builds behind its streets: metres from wall to wall across a lane,
// the usual depth of a row, and the space between two neighbours.
struct InnerFabric { int lane,depth,gap; };
static constexpr InnerFabric innerFabric(Zone zone) {
    switch (zone) {
    case Zone::Lantern: return {10,21,2};
    case Zone::WestQuay: return {13,27,2};
    case Zone::Kiln: case Zone::Breakwater: return {16,33,6};
    case Zone::Helix: return {18,30,13};
    default: return {13,30,2};
    }
}

class BlockPlan {
    using Box=BlockGrid::Box;
    // A lane follows the grid. `upright` runs along its second axis.
    struct Lane { bool upright; int at,from,to; };
    static constexpr int smallest=12, passage=4, drive=7, corner=11, alley=8;

    City& city;
    YardIndex& index;
    BlockGrid grid;
    const float reach;
    Zone zone;
    InnerFabric fabric;
    Rng rng;
    float rise;
    const Road* bore=nullptr; // Passes far below the block.
    std::vector<Lane> lanes;
    std::vector<Box> corridors,sites,places;
    std::vector<V2> furniture; // On the pavements around the block.

    static bool meet(Box a,Box b) { return a.x0<b.x1 && b.x0<a.x1 && a.y0<b.y1 && b.y0<a.y1; }
    static Box grow(Box b,int m) { return {b.x0-m,b.y0-m,b.x1+m,b.y1+m}; }
    // From a line along the grid, a..b metres along it and near..far metres to one side.
    static Box plot(bool upright,int line,int sign,int a,int b,int near,int far) {
        const int lo=line+(sign>0 ? near : -far),hi=line+(sign>0 ? far : -near);
        return upright ? Box{lo,a,hi,b} : Box{a,lo,b,hi};
    }

    void survey() {
        const V2 size{float(grid.w),float(grid.h)},middle=grid.world(size*.5f);
        index.each(middle,grid.axis,size,[&](V2 center,V2 front,V2 taken,float bottom,bool buildingsOnly) {
            grid.mark(bottom>terrainAt(center)+infillTop+roofGap ? BlockGrid::Low :
                      buildingsOnly ? BlockGrid::Kept : BlockGrid::Shut,center,front,taken);
        });
        const float search=.5f*len(size)+reach;
        for (int cy=cellCoord(middle.y-search);cy<=cellCoord(middle.y+search);++cy)
            for (int cx=cellCoord(middle.x-search);cx<=cellCoord(middle.x+search);++cx) {
                const auto cell=city.cells.find(cellKey(cx,cy));
                if (cell==city.cells.end()) continue;
                for (Span span:cell->second.spans) street(span);
                for (int id:cell->second.lots) {
                    const Lot& lot=city.lots[id];
                    // Shop windows stand a metre out from the wall.
                    if (lot.landmark==Landmark::None)
                        grid.mark(BlockGrid::Wall,lot.base.xy()+dir(lot.yaw)*.5f,dir(lot.yaw),lot.size+V2{1,0});
                }
                for (const Footprint& f:cell->second.fixtures) {
                    if (f.base.z>=terrainAt(f.base.xy())+2.5f || sunken(f)) continue;
                    if (f.fixture==Fixture::Solid) grid.mark(BlockGrid::Wall,f.base.xy(),dir(f.yaw),f.size);
                    const V2 p=grid.local(f.base.xy());
                    if (p.x>-9 && p.y>-9 && p.x<grid.w+9 && p.y<grid.h+9 && grid.outside(int(std::floor(p.x)),int(std::floor(p.y))))
                        furniture.push_back(p);
                }
                for (const Lot& yard:cell->second.yards) {
                    // Alleys and courts keep four metres free along the middle.
                    const V2 front=dir(yard.yaw),side=right(front);
                    if (yard.use!=Lot::Use::Alley && yard.use!=Lot::Use::Court) {
                        grid.mark(BlockGrid::Wall,yard.base.xy(),front,yard.size);
                        continue;
                    }
                    const float strip=.5f*yard.size.y-2;
                    for (float sign:{-1.f,1.f})
                        grid.mark(BlockGrid::Wall,yard.base.xy()+side*(sign*(2+strip*.5f)),front,{yard.size.x,strip});
                }
            }
        grid.total();
    }

    void street(Span span) {
        const Road& road=city.roads[span.road];
        const V3 from=road.path[span.segment],to=road.path[span.segment+1];
        const float c=streetReserve(road),ground=terrainAt(((from+to)*.5f).xy());
        // Twelve metres hold the road, its lining and enough soil to build on.
        if (road.deck==Deck::Tunnel && std::max(from.z,to.z)+12<ground) {
            bore=&road;
            return;
        }
        const bool high=road.deck==Deck::Viaduct && std::min(from.z,to.z)-6>=ground+infillTop+roofGap;
        const auto layer=high ? BlockGrid::Low : BlockGrid::Shut;
        V2 a=grid.local(from.xy()),b=grid.local(to.xy());
        if (b.x<a.x) std::swap(a,b);
        // The reach of cutsLot is square in the axes of the lot.
        const float up=b.y<a.y ? -c : c;
        const std::array band{a+V2{-c,up},a+V2{-c,-up},a+V2{c,-up},b+V2{c,-up},b+V2{c,up},b+V2{-c,up}};
        grid.mark(layer,band);
        grid.mark(layer,((from+to)*.5f).xy(),unit((to-from).xy(),V2{1,0}),{len((to-from).xy())+2*c+.25f,2*c+.25f});
    }

    // Whether lamps, benches or stops stand on the pavement in front of a lane.
    bool obstructed(bool upright,int at,int end,bool last) const {
        return std::any_of(furniture.begin(),furniture.end(),[&](V2 p) {
            const float ahead=((upright ? p.y : p.x)-end)*(last ? 1.f : -1.f);
            return std::abs((upright ? p.x : p.y)-at-.5f)<4.6f && ahead>-1 && ahead<9;
        });
    }

    // Lay the lanes that open the most land, best first. Line them up with the ways in
    // from the street where that costs little, and cut long rows with cross lanes.
    void layLanes() {
        // Two metres are fine enough to choose them. The rows measure the land again.
        const int w=grid.w/2,h=grid.h/2,half=fabric.lane/2,depth=fabric.depth;
        std::vector<std::uint8_t> land(std::size_t(w*h));
        std::array<std::vector<std::uint8_t>,2> passable;
        for (auto& p:passable) p.resize(land.size());
        for (int y=0;y<h;++y) for (int x=0;x<w;++x) {
            const Box spot{2*x,2*y,2*x+2,2*y+2};
            const auto i=std::size_t(y*w+x);
            land[i]=grid.clear(BlockGrid::Shut,spot) && grid.clear(BlockGrid::Kept,spot);
            if (grid.outside(2*x,2*y)) continue;
            passable[0][i]=grid.clear(BlockGrid::Wall,plot(false,2*y,1,2*x,2*x+2,-3,drive-3));
            passable[1][i]=grid.clear(BlockGrid::Wall,plot(true,2*x,1,2*y,2*y+2,-3,drive-3));
        }
        std::array<std::vector<std::uint8_t>,4> room;
        for (auto& r:room) r.resize(land.size());
        unsigned entered=0;
        // A strip too thin for one more row behind this one is wasted ground.
        const auto served=[&](int free) {
            if (free<smallest+passage) return 0.f;
            const int spare=free-passage-depth;
            return spare<=0 ? float(free-passage) : depth-(spare<smallest+passage ? .5f*spare : 0.f);
        };
        for (int round=0;round<10;++round) {
            measure(land,room,w,h);
            const bool crossed=std::any_of(lanes.begin(),lanes.end(),[&](const Lane& l) { return l.upright!=lanes[0].upright; });
            const float least=round && !crossed ? -1e9f : 20.f*depth;
            float best=least;
            Lane pick{};
            unsigned sides=0;
            for (bool upright:{false,true}) {
                if (round && !crossed && upright==lanes[0].upright && best>least) continue;
                const int across=2*(upright ? w : h),along=2*(upright ? h : w);
                const auto cell=[&](int p,int a) { return std::size_t(upright ? a/2*w+p/2 : p/2*w+a/2); };
                const auto out=[&](int p,int a) { return upright ? grid.outside(p,a) : grid.outside(a,p); };
                const auto open=[&](int p,int a) { return a<along && passable[upright][cell(p,a)]; };
                for (int p=(half+3)/2*2;p<across-half-2;p+=2) {
                    for (int a=0;a<along;) {
                        if (!open(p,a)) {
                            a+=2;
                            continue;
                        }
                        const int start=a;
                        int first=-1,last=-1;
                        float gain=0;
                        for (;open(p,a);a+=2) {
                            const float both=served(room[upright ? 0 : 2][cell(p-half,a)])+served(room[upright ? 1 : 3][cell(p+half+1,a)]);
                            if (both<=0) continue;
                            if (first<0) first=a;
                            last=a+2;
                            gain+=2*both;
                        }
                        const int stop=a;
                        int from=first<0 ? stop : first,to=last<0 ? start : last;
                        unsigned ends=0;
                        for (int end:{0,1}) {
                            int b=end ? stop : start-1;
                            const unsigned side=1u<<(2*upright+end);
                            const float value=(entered&side ? 14.f : 40.f)*depth;
                            if (out(p,b)) {
                                ends|=side;
                                gain+=obstructed(upright,p,b,end) ? .2f*value : value;
                                (end ? to : from)=end ? stop : start;
                                continue;
                            }
                            // An alley or a court is a narrow way in.
                            while (!out(p,b) && grid.clear(BlockGrid::Wall,plot(upright,p,1,b,b+1,-2,2))) b+=end ? 1 : -1;
                            if (!out(p,b)) continue;
                            gain+=.5f*value;
                            (end ? to : from)=end ? stop : start;
                        }
                        bool apart=true,joined=false;
                        for (const Lane& other:lanes) {
                            if (other.upright==upright) {
                                if (std::abs(other.at-p)<fabric.lane+smallest+2 && other.from<to && from<other.to) apart=false;
                                continue;
                            }
                            if (other.at<start || other.at>=stop || p<other.from || p>=other.to) continue;
                            joined=true;
                            from=std::min(from,std::max(start,other.at-half));
                            to=std::max(to,std::min(stop,other.at+half));
                            int nearest=std::min(p-other.from,other.to-p);
                            for (const Lane& third:lanes)
                                if (third.upright==upright && other.at>=third.from && other.at<third.to) nearest=std::min(nearest,std::abs(third.at-p));
                            gain+=(nearest>=2*depth ? 14.f : nearest>=depth ? 5.f : -12.f)*depth;
                        }
                        gain-=.25f*fabric.lane*(to-from);
                        if (!apart || to-from<24 || gain<=best || (round && !crossed && !joined && upright!=lanes[0].upright)) continue;
                        best=gain;
                        pick={upright,p,from,to};
                        sides=ends;
                    }
                }
            }
            if (best<=least) break;
            entered|=sides;
            lanes.push_back(pick);
            corridors.push_back(plot(pick.upright,pick.at,1,pick.from,pick.to,-half,fabric.lane-half));
            for (int a=pick.from/2*2;a<std::min(pick.to,2*(pick.upright ? h : w));a+=2) for (int sign:{-1,1}) {
                const int p=(pick.at+sign*half+(sign>0))/2;
                const int free=room[std::size_t(2*!pick.upright+(sign>0))][std::size_t(pick.upright ? a/2*w+p : p*w+a/2)];
                const int row=free<smallest+passage ? 0 : free-passage-depth<smallest+passage ? free : depth+passage;
                const Box taken=plot(pick.upright,pick.at,sign,a,a+2,-1,half+row);
                for (int y=std::max(0,taken.y0/2);y<std::min(h,(taken.y1+1)/2);++y)
                    for (int x=std::max(0,taken.x0/2);x<std::min(w,(taken.x1+1)/2);++x) land[std::size_t(y*w+x)]=0;
            }
        }
    }

    // Free metres to the left of, right of, above and below each cell edge.
    static void measure(const std::vector<std::uint8_t>& land,std::array<std::vector<std::uint8_t>,4>& room,int w,int h) {
        const auto next=[](bool open,int run) { return std::uint8_t(open ? std::min(run+2,200) : 0); };
        for (int y=0;y<h;++y) {
            const auto row=std::size_t(y*w);
            room[0][row]=0;
            for (int x=1;x<w;++x) room[0][row+x]=next(land[row+x-1],room[0][row+x-1]);
            int run=0;
            for (int x=w-1;x>=0;--x) room[1][row+x]=std::uint8_t(run=next(land[row+x],run));
            for (int x=0;x<w;++x) room[2][row+x]=y ? next(land[row-w+x],room[2][row-w+x]) : std::uint8_t(0);
        }
        for (int y=h-1;y>=0;--y) {
            const auto row=std::size_t(y*w);
            for (int x=0;x<w;++x) room[3][row+x]=next(land[row+x],y+1<h ? room[3][row+w+x] : 0);
        }
    }

    // Shut layers hold for the walls. The passage around them only has to miss solid things.
    bool vacant(Box box,Box around,bool building) const {
        if (!grid.clear(BlockGrid::Shut,box) || (building && !grid.clear(BlockGrid::Kept,box)) ||
            !grid.clear(BlockGrid::Wall,around)) return false;
        const int apart=building ? std::max(0,fabric.gap-passage-2) : 0;
        for (Box site:sites) if (meet(site,grow(around,apart))) return false;
        return std::none_of(corridors.begin(),corridors.end(),[&](Box lane) { return meet(lane,box); });
    }

    // The exact rules of the street frontages and yards, in world space.
    bool raise(Lot lot,Box box) {
        const V2 p=lot.base.xy(),front=dir(lot.yaw);
        const bool building=lot.use==Lot::Use::Infill;
        lot.base.z=terrainAt(p);
        if (!dryFootprint(lot,front) || !preservesViews(lot,front,city.garage.p.xy())) return false;
        if (building) {
            frameExchange(lot,front);
            if (lot.height<7 || !levelSite(lot,front)) return false;
        } else {
            float low=lot.base.z,high=low;
            for (int i=-2;i<=2;++i) for (int j=-2;j<=2;++j) {
                const float z=terrainAt(p+front*(lot.size.x*.25f*i)+right(front)*(lot.size.y*.25f*j));
                low=std::min(low,z);
                high=std::max(high,z);
            }
            // The paving follows the slope, so only keep it as gentle as in the older yards.
            if (high-low>std::min(1.2f,.045f*std::max(lot.size.x,lot.size.y))) return false;
        }
        const float steps=building ? 2.2f : 0.f;
        if (index.blocked(p+front*(steps*.5f),front,lot.size+V2{steps,0},clearanceTop(lot),building) ||
            !yardClearOfStreets(city,lot,front,reach,bore)) return false;
        Cell& owner=city.cells.at(cellKey(cellCoord(p.x),cellCoord(p.y)));
        if (building) addInfill(city,owner,index,lot);
        else {
            lot.base.z+=Shelf-6;
            owner.yards.push_back(lot);
            index.add(lot,1.5f);
        }
        sites.push_back(box);
        return true;
    }

    static std::uint32_t siteSeed(V2 p,Lot::Use use) {
        return mixBits(mixBits(std::uint32_t(std::lround(p.x*10)))^std::uint32_t(std::lround(p.y*10))^std::uint32_t(use));
    }

    // Face the building towards the line that the box was plotted from.
    Lot site(Box box,bool upright,int sign,Lot::Use use) const {
        Lot lot;
        const V2 size{float(box.x1-box.x0),float(box.y1-box.y0)};
        const V2 p=grid.world(V2{box.x0+size.x*.5f,box.y0+size.y*.5f});
        lot.base={p,terrainAt(p)};
        lot.size=upright ? size : V2{size.y,size.x};
        lot.yaw=heading((upright ? grid.axis : right(grid.axis))*float(-sign));
        lot.zone=zoneAt(p);
        lot.seed=siteSeed(p,use);
        lot.use=use;
        return lot;
    }

    bool house(Box box,Box around,bool upright,int sign,float previous) {
        if (!vacant(box,around,true)) return false;
        Lot lot=site(box,upright,sign,Lot::Use::Infill);
        lot.height=streetLot(lot.base.xy(),lot.seed,previous,rise,false).height;
        if (!grid.clear(BlockGrid::Low,box)) lot.height=infillHeight(lot);
        const float roof=lot.zone==Zone::Lantern ? 12+3*float(lot.seed%5) : 26+2*float(lot.seed%18);
        const float storey=lot.zone==Zone::Lantern ? 3.3f : lot.zone==Zone::WestQuay ? 3.6f : 3.9f;
        if (lot.height>roof) lot.height-=storey*std::ceil((lot.height-roof)/storey);
        return raise(lot,box);
    }

    // Straight fronts along a line, with as much depth as the ground behind them allows.
    // Along a street, step back as far as its reserve demands and close up to the neighbours.
    void packRow(bool upright,int line,int sign,int from,int to,bool street=false) {
        float previous=0;
        const int beside=street ? 2 : passage;
        int end=-100;
        for (int a=from,count=0;a+smallest<=to;) {
            int back=0;
            const auto least=[&] { return plot(upright,line,sign,a,a+smallest,back,back+smallest); };
            while (street && back<14 && !grid.clear(BlockGrid::Shut,least())) ++back;
            if (!grid.clear(BlockGrid::Shut,least())) {
                ++a;
                continue;
            }
            const Box spot=least();
            const V2 p=grid.world({(spot.x0+spot.x1)*.5f,(spot.y0+spot.y1)*.5f});
            const Lot model=streetLot(p,siteSeed(p,Lot::Use::Building),previous,rise,false);
            const int usual=clamp(model.size.x,smallest,45),widest=clamp(model.size.y,smallest,36);
            bool built=false;
            for (int front=widest;front>=smallest && !built;front-=3) {
                if (a+front>to) continue;
                const auto body=[&](int depth) { return plot(upright,line,sign,a,a+front,back,back+depth); };
                const auto around=[&](int depth) {
                    return plot(upright,line,sign,std::max(a-beside,std::min(a,end+1)),a+front+beside,street ? 0 : -2,back+depth+passage);
                };
                int depth=45;
                while (depth>=smallest && !vacant(body(depth),around(depth),true)) depth-=3;
                if (depth<smallest) continue;
                // Leave the rest to another row only if one fits.
                if (street || depth-usual>=smallest+passage) depth=std::min(depth,usual);
                built=house(body(depth),around(depth),upright,sign,previous);
                if (!built) continue;
                previous=city.lots.back().height;
                end=a+front;
                a=end+fabric.gap;
                if (!street && fabric.gap<passage && ++count%2==0) a=end+alley;
            }
            if (!built) ++a;
        }
    }

    bool place(Box box,bool upright,int sign) {
        const bool cars=zone!=Zone::Lantern && rng.index(100)<(zone==Zone::Kiln ? 60 : 30);
        if (!raise(site(box,upright,sign,cars ? Lot::Use::Parking : Lot::Use::Court),box)) return false;
        places.push_back(box);
        return true;
    }

    // One open place for every three hectares, the largest that fits where two lanes cross.
    void openPlaces() {
        const int area=grid.w*grid.h;
        const float target=1.2f*clamp(area*.045f,480.f,1800.f);
        struct Corner { Box box; int size; bool upright; int sign; };
        std::vector<Corner> corners;
        for (const Lane& a:lanes) for (const Lane& b:lanes) {
            if (!a.upright || b.upright || a.at<b.from || a.at>=b.to || b.at<a.from || b.at>=a.to) continue;
            for (int sx:{-1,1}) for (int sy:{-1,1})
                for (int dx=16;dx<=64;dx+=4) for (int dy=16;dy<=64;dy+=4) {
                    if (dx*dy>target || std::max(dx,dy)>2*std::min(dx,dy) || std::min(dx,dy)>48) continue;
                    const int x=a.at+sx*(fabric.lane/2+1),y=b.at+sy*(fabric.lane/2+1);
                    const Box box{sx>0 ? x : x-dx,sy>0 ? y : y-dy,sx>0 ? x+dx : x,sy>0 ? y+dy : y};
                    if (vacant(box,grow(box,2),false)) corners.push_back({box,dx*dy,dx>=dy,dx>=dy ? sx : sy});
                }
        }
        std::stable_sort(corners.begin(),corners.end(),[](const Corner& a,const Corner& b) { return a.size>b.size; });
        std::size_t wanted=std::size_t(std::max(1,area/30000));
        for (const Corner& c:corners) {
            if (places.size()==wanted) break;
            if (std::none_of(places.begin(),places.end(),[&](Box p) { return meet(grow(p,50),c.box); })) place(c.box,c.upright,c.sign);
        }
    }

    // Where a rule keeps buildings out, a square takes the ground.
    void fillPlaces() {
        static constexpr std::array<V2,6> sizes{{{48,36},{36,28},{28,20},{20,20},{20,16},{16,16}}};
        for (V2 size:sizes) for (bool upright:{false,true}) {
            const int dx=int(upright ? size.x : size.y),dy=int(upright ? size.y : size.x);
            for (int y=2;y+dy<=grid.h;y+=4) for (int x=2;x+dx<=grid.w;x+=4) {
                const Box box{x,y,x+dx,y+dy};
                if (vacant(box,grow(box,2),false)) place(box,upright,1);
            }
        }
    }

    // Whatever is still wide open takes a building that a car can drive around.
    void closeGaps() {
        static constexpr std::array<V2,7> sizes{{{36,30},{30,24},{24,24},{24,18},{18,18},{18,12},{12,12}}};
        for (V2 size:sizes) {
            if (size.y>fabric.depth) continue;
            for (int y=2;y+smallest<=grid.h;y+=3) for (int x=2;x+smallest<=grid.w;x+=3) {
                if (!grid.clear(BlockGrid::Shut,{x,y,x+smallest,y+smallest})) continue;
                int widest=0,pick=-1;
                Box found{};
                for (int side=0;side<4;++side) {
                    const bool upright=side<2;
                    const int sign=side%2 ? 1 : -1,dx=int(upright ? size.x : size.y),dy=int(upright ? size.y : size.x);
                    const Box box{x,y,x+dx,y+dy};
                    if (!vacant(box,grow(box,passage),true)) continue;
                    // Look out over the widest free ground.
                    const int face=upright ? (sign>0 ? x : x+dx) : (sign>0 ? y : y+dy);
                    int view=6;
                    while (view<=30 && vacantAhead(plot(upright,face,-sign,upright ? y : x,upright ? y+dy : x+dx,0,view))) view+=6;
                    if (view>widest) {
                        widest=view;
                        pick=side;
                        found=box;
                    }
                }
                if (pick>=0 && widest>6) house(found,grow(found,passage),pick<2,pick%2 ? 1 : -1,0);
            }
        }
    }

    // The small yards of the streets line the lanes as well: truck bays, parked cars, counters
    // and gardens, and alleys in the passages between the houses.
    void furnish() {
        struct Kind { Lot::Use use; int depth,width,apart; };
        static constexpr std::array<Kind,4> kinds{{{Lot::Use::Loading,16,12,30},{Lot::Use::Parking,12,15,40},
                                                    {Lot::Use::Court,7,11,20},{Lot::Use::Alley,13,5,8}}};
        for (const Kind& kind:kinds) for (const Lane& lane:lanes) for (int sign:{-1,1}) {
            const int line=lane.at+(sign>0 ? fabric.lane-fabric.lane/2 : -fabric.lane/2);
            for (int a=lane.from;a+kind.width<=lane.to;++a) {
                const Box box=plot(lane.upright,line,sign,a,a+kind.width,1,1+kind.depth);
                if (!vacant(box,box,false)) continue;
                Lot yard=site(box,lane.upright,sign,kind.use);
                if (kind.use==Lot::Use::Alley) yard.size.y=alleyWidth;
                if (yardAllowed(kind.use,yard.base.xy(),yard.zone,yard.seed) && raise(yard,box)) a+=kind.width+kind.apart;
            }
        }
    }

    // The free middle of every lane is an alley of its own. Where two lanes meet, the one that
    // runs on goes first, and the older one at a crossing.
    void pave() {
        const auto through=[](const Lane& lane,const Lane& over) { return lane.from<=over.at-3 && lane.to>=over.at+drive-3; };
        for (const Lane& lane:lanes) {
            for (int a=lane.from,b=a;b<=lane.to;++b) {
                const bool crossed=std::any_of(lanes.begin(),lanes.end(),[&](const Lane& over) {
                    if (over.upright==lane.upright || b<over.at-3 || b>=over.at+drive-3 ||
                        over.from>=lane.at+drive-3 || over.to<=lane.at-3) return false;
                    const bool first=through(over,lane);
                    return first==through(lane,over) ? &over<&lane : first;
                });
                if (b<lane.to && !crossed) continue;
                // The far side of a junction is no lane yet.
                const int run=b-a,parts=run>fabric.lane/2 ? (run+31)/32 : 0;
                for (int k=0;k<parts;++k) {
                    const Lot way=site(plot(lane.upright,lane.at,1,a+run*k/parts,a+run*(k+1)/parts,-3,drive-3),!lane.upright,1,Lot::Use::Alley);
                    Cell& owner=city.cells.at(cellKey(cellCoord(way.base.x),cellCoord(way.base.y)));
                    owner.yards.push_back(way);
                    owner.yards.back().base.z+=Shelf-6;
                }
                a=b+1;
            }
        }
    }

    bool vacantAhead(Box box) const {
        if (!grid.clear(BlockGrid::Wall,box)) return false;
        return std::none_of(sites.begin(),sites.end(),[&](Box site) { return meet(site,box); });
    }

public:
    BlockPlan(City& c,YardIndex& i,std::span<const V2> outline,float r)
        : city(c),index(i),grid(outline),reach(r),
          zone(zoneAt(grid.world(V2{float(grid.w),float(grid.h)}*.5f))),fabric(innerFabric(zone)),
          rng{siteSeed(grid.origin,Lot::Use::Building)},rise(rng.range(.22f,1.18f)) {}

    void build() {
        if (grid.origin.y>CityEdge) return; // The Skyport's own loops.
        survey();
        layLanes();
        for (bool upright:{false,true}) for (int sign:{-1,1}) {
            const int across=upright ? grid.w : grid.h,along=upright ? grid.h : grid.w;
            packRow(upright,sign>0 ? 0 : across,sign,corner,along-corner,true);
        }
        openPlaces();
        for (std::size_t i=0;i<lanes.size();++i) {
            const Lane lane=lanes[i];
            packRow(lane.upright,lane.at-fabric.lane/2,-1,lane.from,lane.to);
            packRow(lane.upright,lane.at+fabric.lane-fabric.lane/2,1,lane.from,lane.to);
        }
        closeGaps();
        fillPlaces();
        furnish();
        pave();
    }
};

void buildBlocks(City& city,const std::vector<std::vector<V2>>& outlines) {
    YardIndex index(city);
    index.reserveYards(city);
    index.reservePeaks(city);
    for (const auto& [key,cell]:city.cells)
        for (const Lot& yard:cell.yards) index.add(yard,1.5f);
    const float reach=spanSearchRadius(city)+.2f;
    for (const auto& outline:outlines) BlockPlan(city,index,outline,reach).build();
}

// One slab carries a whole works site.
static bool flatSite(const City& city,const Lot& lot,V2 front) {
    const V2 half=lot.size*.5f;
    const int nx=int(std::ceil(half.x/3)),ny=int(std::ceil(half.y/3));
    const float level=lot.zone==Zone::Speedway ? city.landHeight(lot.base.xy()) : Shelf; // Higher inside the oval.
    for (int i=0;i<=nx;++i) for (int j=0;j<=ny;++j) {
        const V2 p=lot.base.xy()+front*(lot.size.x*i/nx-half.x)+right(front)*(lot.size.y*j/ny-half.y);
        if (std::abs(city.landHeight(p)-level)>.05f) return false;
    }
    return true;
}

// The islands' runways, lanes and yards were paved first. Trees keep to the grass beside them, and the Speedway's
// yards take whatever fits into them.
static bool onTurf(const Lot& lot,V2 front) {
    const bool race=lot.zone==Zone::Speedway;
    if (race && speedway::nearest(lot.base.xy()).offset>0 && lot.use!=Lot::Use::Green) return true;
    const V2 half=lot.size*.5f;
    const int nx=int(std::ceil(half.x/3)),ny=int(std::ceil(half.y/3)); // Every six metres.
    for (int i=0;i<=nx;++i) for (int j=0;j<=ny;++j) {
        const V2 p=lot.base.xy()+front*(lot.size.x*i/nx-half.x)+right(front)*(lot.size.y*j/ny-half.y);
        if (race ? speedway::grip(p)!=speedway::TurfGrip : !openAirfield(p,lot.height>5 ? 6 : 1.5f)) return false;
    }
    return true;
}

void OpenLand::keep(const Footprint& box) const { index.add(box,0); }

bool OpenLand::place(Lot lot,float gap,const Road* entrance) const {
    const V2 p=lot.base.xy(),front=dir(lot.yaw),half=lot.size*.5f;
    const auto owner=city.cells.find(cellKey(cellCoord(p.x),cellCoord(p.y)));
    if (owner==city.cells.end()) return false;
    const bool building=lot.use==Lot::Use::Building || lot.use==Lot::Use::Infill,green=lot.use==Lot::Use::Green;
    if (green && !lot.beneath) lot.height=14;
    lot.zone=zoneAt(p);
    const bool isle=p.y>CityEdge;
    lot.base.z=building ? terrainAt(p) : isle ? Shelf : city.landHeight(p);
    if (building) {
        const float height=lot.height;
        frameExchange(lot,front);
        if (lot.height<std::min(height,7.f)) return false;
    }
    if (index.blocked(p,front,lot.size+V2{2*gap,2*gap},clearanceTop(lot),building,green)) return false;
    if (isle && !building) lot.base.z=city.landHeight(p); // The race track's ground takes long to work out.
    // Every protected sight line runs from a deck, well above a parked truck.
    const bool low=(lot.use==Lot::Use::Works || lot.beneath) && lot.height<=5;
    if (!yardClearOfStreets(city,lot,front,reach,entrance) || (!low && !preservesViews(lot,front,city.garage.p.xy()))) return false;
    if (isle && !onTurf(lot,front)) return false;
    // Open land runs on to the foot of the hills, past the last street.
    if (!dryFootprint(lot,front,isle ? MapHigh : V2{3327,2815}) || (!green && !levelSite(lot,front))) return false;
    if ((lot.use==Lot::Use::Works || (isle && !green)) && !flatSite(city,lot,front)) return false;
    // Closed blocks are laid out on their own, but leave out what lies under a deck. Test the edges as well
    // as the corners, and there the whole site, so that none lies across the rim of the raised paving.
    const bool raised=lot.beneath && owner->second.onPromenade(p);
    const int nx=lot.beneath ? int(std::ceil(half.x/3)) : 1,ny=lot.beneath ? int(std::ceil(half.y/3)) : 1;
    for (int i=-nx;i<=nx;++i) for (int j=-ny;j<=ny;++j) {
        const V2 q=p+front*(half.x*float(i)/float(nx))+right(front)*(half.y*float(j)/float(ny));
        const auto cell=city.cells.find(cellKey(cellCoord(q.x),cellCoord(q.y)));
        if (cell==city.cells.end() || cell->second.onPromenade(q)!=raised) return false;
    }
    if (building) addInfill(city,owner->second,index,lot);
    else {
        index.add(lot,1.5f);
        owner->second.yards.push_back(lot);
    }
    return true;
}

bool OpenLand::site(const LandUse& use,V2 p,float yaw,float lane) const {
    Lot lot{{{p,0},use.size,yaw,use.height,Fixture::Solid,use.variant}};
    lot.use=use.use;
    lot.seed=siteSeed(p);
    if (p.y<CityEdge || use.use!=Lot::Use::Works || use.variant!=std::uint8_t(Works::Shed)) return place(lot,lane);
    // A hall on the islands comes with a lane along its doors.
    constexpr float lead=11;
    const V2 front=dir(yaw);
    Lot whole=lot;
    whole.size.x+=lead;
    whole.base+=V3{front*(lead*.5f),0};
    if (!place(whole,lane)) return false;
    auto& yards=city.cells.at(cellKey(cellCoord(whole.base.x),cellCoord(whole.base.y))).yards;
    whole=yards.back();
    Lot way=whole;
    way.use=Lot::Use::Alley;
    way.size={use.size.y,lead};
    way.yaw=yaw+Pi*.5f;
    way.base+=V3{front*(use.size.x*.5f),0};
    whole.size=use.size;
    whole.base+=V3{front*(lead*-.5f),0};
    yards.back()=whole;
    yards.push_back(way);
    return true;
}

void OpenLand::fill(const LandArea& area) const {
    for (std::size_t k=0;k<area.mix.size();++k) {
        const LandUse& kind=area.mix[k];
        const bool turned=std::abs(std::sin(area.yaw))>.5f;
        const V2 size=turned ? V2{kind.size.y,kind.size.x} : kind.size;
        const bool bays=kind.use==Lot::Use::Works && kind.variant==std::uint8_t(Works::Bays);
        const float lane=bays ? .5f : area.lane,step=std::clamp(std::min(size.x,size.y)*.25f,3.f,8.f);
        for (float y=area.lo.y+size.y*.5f;y<=area.hi.y-size.y*.5f;y+=step) {
            for (float x=area.lo.x+size.x*.5f;x<=area.hi.x-size.x*.5f;x+=step) {
                // Each kind keeps to its own patches, so the same things stand together.
                if (int(mixBits(unsigned(cellCoord(x*1.4f))*73856093u^unsigned(cellCoord(y*1.4f))*19349663u^unsigned(k*7919))%100)>=kind.share) continue;
                if (site(kind,{x,y},area.yaw,lane)) x+=size.x+lane+1.5f-step;
            }
        }
    }
}

void OpenLand::frontage(V2 a,V2 b,float setback) const {
    const V2 axis=unit(b-a),out=right(axis);
    const float length=len(b-a);
    int count=0;
    for (float s=0;s<length-15;) {
        const V2 at=a+axis*s;
        Rng rng{siteSeed(at)};
        const float tall=patchy(at+V2{211,87},130);
        Lot lot{{{},{3.f*(6+rng.index(5)),3.f*(6+rng.index(7))},heading(-out)}};
        lot.seed=rng.next();
        lot.height=7.2f+3.6f*float(rng.index(tall>.52f ? 9 : 4));
        bool built=false;
        for (;!built && lot.size.y>=15;lot.size.y-=built ? 0 : 6) {
            lot.base=V3{at+axis*(lot.size.y*.5f)+out*(setback+lot.size.x*.5f),0};
            built=place(lot,1.1f);
        }
        s+=built ? lot.size.y+(++count%3 ? 2.7f : 8.f) : 3;
    }
}

bool yardPaved(const City& city,V2 p) {
    const int column=cellCoord(p.x),row=cellCoord(p.y);
    for (int y=row-1;y<=row+1;++y) for (int x=column-1;x<=column+1;++x) {
        const auto cell=city.cells.find(cellKey(x,y));
        if (cell!=city.cells.end() && std::any_of(cell->second.yards.begin(),cell->second.yards.end(),[p](const Lot& yard) {
            const V2 d=p-yard.base.xy(),axis=dir(yard.yaw);
            return yard.use!=Lot::Use::Green && std::abs(dot(d,axis))<=yard.size.x*.5f && std::abs(cross(axis,d))<=yard.size.y*.5f;
        })) return true;
    }
    return false;
}

void OpenLand::connect(const Lot& site,Lot way) const {
    constexpr float longest=60,gap=1.6f,verge=3.6f; // The site keeps its distance, and people walk along the street.
    struct Run {V2 from,out; float length,onward; const Road* street;};
    std::vector<Run> runs;
    const V2 axis=dir(site.yaw);
    for (int k=0;k<4;++k) {
        const V2 out=(k&1 ? right(axis) : axis)*(k&2 ? -1.f : 1.f);
        const V2 size=k&1 ? V2{site.size.y,site.size.x} : site.size;
        const float spare=(size.y-way.size.y)*.5f;
        for (float shift:{0.f,-spare,spare}) {
            const V2 from=site.base.xy()+out*(size.x*.5f)+right(out)*shift;
            Run run{from,out,longest,0,nullptr};
            const int x=cellCoord(from.x),y=cellCoord(from.y);
            for (int j=y-1;j<=y+1;++j) for (int i=x-1;i<=x+1;++i) {
                const auto cell=city.cells.find(cellKey(i,j));
                if (cell==city.cells.end()) continue;
                for (Span span:cell->second.spans) {
                    const Road& road=city.roads[span.road];
                    if (road.deck!=Deck::Ground || road.kind==Street::Ramp || road.kind==Street::Express || road.kind==Street::Track) continue;
                    const V2 a=road.path[span.segment].xy(),along=road.path[span.segment+1].xy()-a;
                    const float turn=cross(out,along),slant=std::abs(turn)/len(along);
                    if (slant<.75f) continue;
                    const float t=cross(a-from,along)/turn,u=cross(a-from,out)/turn,free=t-(road.halfWidth+verge)/slant-gap;
                    if (t>0 && u>=0 && u<=1 && free<run.length) run={from,out,free,verge/slant-.3f,&road};
                }
            }
            if (!run.street) continue;
            if (run.length<1) return; // It lies on the street already.
            runs.push_back(run);
        }
    }
    std::sort(runs.begin(),runs.end(),[](const Run& a,const Run& b) {return a.length<b.length;});
    for (const Run& run:runs) {
        way.base={run.from+run.out*(gap+run.length*.5f),0};
        way.yaw=heading(run.out);
        way.size.x=run.length;
        if (!place(way,0,run.street)) continue;
        Lot& laid=city.cells.at(cellKey(cellCoord(way.base.x),cellCoord(way.base.y))).yards.back();
        laid.base+=V3{run.out*((run.onward-gap)*.5f),0};
        laid.size.x+=run.onward+gap;
        return;
    }
}

void fillOpenLand(City& city) {
    YardIndex index(city);
    index.reserveYards(city);
    std::vector<Lot> squares=places::cornerSquares();
    std::erase_if(squares,[&](Lot& square) {return !places::fits(city,square);});
    for (auto& [key,cell]:city.cells) {
        std::erase_if(cell.yards,[&](const Lot& yard) {
            return std::any_of(squares.begin(),squares.end(),[&](const Lot& square) {
                return parcelsOverlap(square.base.xy()-yard.base.xy(),dir(yard.yaw),yard.size,dir(square.yaw),square.size,1.6f);
            });
        });
        for (const Lot& square:squares) if (key==cellKey(cellCoord(square.base.x),cellCoord(square.base.y))) cell.yards.push_back(square);
        for (const Lot& yard:cell.yards) index.add(yard,1.5f);
    }
    // A jump needs its run-up, the flight and the braking distance beyond.
    constexpr float margin=12,landing=330;
    for (const Jump& jump:Jumps) {
        const float length=jump.runup+margin+landing;
        index.add({{jump.toe.xy()+jump.direction*(landing-length*.5f),Shelf},{length,jump.width+9},heading(jump.direction)},0);
    }
    const OpenLand land{city,index,spanSearchRadius(city)+.2f};
    promenadeLots(land);
    westsideLots(land);
    eastsideLots(land);
    outskirtsLots(land);
    viaductLots(land);
}
} // namespace night

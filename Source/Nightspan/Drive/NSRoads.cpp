#include "NSRoads.h"
#include "NSSkyport.h"
#include "NSSpeedway.h"
#include <cassert>
#include <initializer_list>
#include <span>

namespace night {

static constexpr V2 Harbor[] = {
    {-2220,2700}, {-1400,2400}, {-800,2080}, {-760,900}, {-840,650},
    {-700,390}, {-680,-290}, {-400,-700}, {430,-700}, {730,-390},
    {730,420}, {820,420}, {820,840}, {690,840}, {690,1740}, {1280,1740},
    {1280,2100}, {1980,2480}, {2400,2700}
};
static constexpr V2 Island[] = {
    {-395,930}, {300,890}, {410,1070}, {410,1710}, {220,1810}, {-395,1810}
};
// Drawn before the site moved toward the city. Reclaimed in one campaign, then trimmed by the weather. The bridges land at both northern corners.
static constexpr V2 Airfield[] = {
    {-1905,3040}, {-1550,3040}, {-1430,3056}, {-1130,3074}, {-620,3080}, {-560,3052}, {-300,3050}, {-250,3084},
    {420,3088}, {980,3076}, {1360,3060}, {1540,3040}, {1905,3040}, {2005,3080}, {2040,3175}, {2040,4240},
    {2026,4420}, {1985,4560}, {1900,4650}, {1770,4680}, {1180,4676}, {1130,4650}, {760,4646}, {700,4672},
    {-240,4680}, {-900,4664}, {-1420,4676}, {-1740,4680}, {-1850,4640}, {-1912,4540}, {-1926,4400},
    {-1960,4290}, {-2022,4200}, {-2040,4090}, {-2040,3175}, {-2005,3080}
};

// The Speedway's island is younger and was filled to a plan: long quays, cut corners and one bight on the seaward side.
// Points are metres from the start line.
static constexpr V2 Raceground[] = {
    {-1070,-844}, {-450,-844}, {-390,-828}, {70,-828}, {130,-844}, {590,-842}, {770,-800}, {900,-680},
    {954,-520}, {962,-300}, {956,-40}, {910,150}, {810,290}, {660,400}, {470,456}, {70,464},
    {-130,452}, {-410,464}, {-750,460}, {-930,430}, {-1040,370}, {-1130,350}, {-1150,300}, {-1150,-770}
};

template<std::size_t N>
static bool insideShore(V2 p, const V2 (&outline)[N]) {
    bool inside = false;
    V2 a = outline[N-1];
    for (V2 b : outline) {
        if ((a.y > p.y) != (b.y > p.y)) {
            float x = a.x + (b.x-a.x) * ((p.y-a.y)/(b.y-a.y));
            if (p.x < x) inside = !inside;
        }
        a = b;
    }
    return inside;
}

static bool onIsland(V2 p) {
    return p.y >= 890 && p.y <= 1810 && p.x >= -395 && p.x <= 410 && insideShore(p, Island);
}

static bool onSkyport(V2 p) {
    using namespace skyport;
    return p.y >= Low.y && p.y <= High.y && p.x >= Low.x && p.x <= High.x && insideShore({p.x,p.y+SkyportShift}, Airfield);
}

static bool onSpeedway(V2 p) {
    using namespace speedway;
    return p.y >= Low.y && p.y <= High.y && p.x >= Low.x && p.x <= High.x && insideShore(p-Start, Raceground);
}

bool waterAt(V2 p) {
    if (p.y >= CityEdge) return !onSkyport(p) && !onSpeedway(p);
    if (p.y < -700 || p.x < -2220 || p.x > 2400) return false;
    return insideShore(p, Harbor) && !onIsland(p);
}

float waterLevel(V2 p) {return speedway::lakeDepth(p)>0 ? speedway::Paving : 0;}

Zone zoneAt(V2 p) {
    if (p.y > CityEdge) return p.x > speedway::Low.x-60 ? Zone::Speedway : Zone::Skyport; // The Lodestar Bridge belongs to the Skyport.
    if (onIsland(p)) return Zone::Breakwater;
    if (p.y < -1100) return p.x < -400 ? Zone::Highbank : Zone::Northline;
    if (p.y < 180) return p.x < 0 ? Zone::Crown : Zone::Helix;
    if (p.x >= 0) return Zone::Kiln;
    return p.y < 900 ? Zone::Lantern : Zone::WestQuay;
}

static void straightTo(std::vector<V3>& path, V3 end) {
    V3 start = path.back();
    int steps = static_cast<int>(std::ceil(len(end-start)/8));
    for (int i=1; i<steps; ++i) path.push_back(lerp(start,end,float(i)/steps));
    if (steps) path.push_back(end);
}

// Use the exact tangent points at both ends so consecutive straights share the arc's heading.
std::vector<V3> fillets(std::initializer_list<V2> points, float radius, float z) {
    std::vector<V3> path{{*points.begin(),z}};
    for (auto p=points.begin()+1; p+1<points.end(); ++p) {
        V2 in = unit(*p-p[-1]), out = unit(p[1]-*p);
        float turn = std::atan2(cross(in,out),dot(in,out));
        float trim = radius * std::tan(0.5f*std::abs(turn));
        V2 entry = *p-in*trim;
        V2 center = entry + right(in)*std::copysign(radius,turn);
        straightTo(path,{entry,z});
        int steps = static_cast<int>(std::ceil(radius*std::abs(turn)/3.2f));
        for (int i=1; i<steps; ++i)
            path.emplace_back(center + rotate(entry-center,turn*i/steps),z);
        path.emplace_back(*p+out*trim,z);
    }
    straightTo(path,{points.end()[-1],z});
    return path;
}

// Authored junctions and grade breaks lie on axis-aligned tangents.
std::vector<V3>::iterator tangentVertex(std::vector<V3>& path, V3 p) {
    for (auto b=path.begin()+1; b!=path.end(); ++b) {
        V3 u = b[-1]-p, v = *b-p;
        if (len2(v)==0) return b;
        if (dot(u,v)<0 && len2(cross(u,v))==0) return path.insert(b,p);
    }
    return path.end();
}

double horizontalLength(std::span<const V3> path) {
    double total = 0;
    for (std::size_t i=1; i<path.size(); ++i) total += len(path[i].xy()-path[i-1].xy());
    return total;
}

// Share the graded lines between pavement and earthworks. The two turnout
// throats and the overlook divide Highbank into four edges before Signal Hill.
static constexpr std::size_t HighbankParts = 4;
static const auto& ridgePaths() {
    static const auto paths = [] {
        auto line = fillets({
            {-2900,-420}, {-2900,-2060}, {-2530,-2450}, {-1750,-2450}, {-1750,-2060},
            {-2400,-1850}, {-2400,-1630}, {-1650,-1630}, {-1400,-1330}, {-1100,-1330},
            {-860,-1970}, {-550,-2360}, {0,-2180}, {1150,-2360}, {2360,-2220},
            {2900,-1780}, {2900,-420}
        },75);
        double total = horizontalLength(line);
        auto elevation = [total](float s) {
            return 6 + 102*(smooth(0,5300,s)-smooth(5500,float(total),s));
        };
        std::array<std::vector<V3>,HighbankParts+1> parts;
        constexpr float cuts[] = {5336,5400,5464};
        std::size_t part = 0;
        parts.front().push_back(line.front());
        double s = 0;
        for (std::size_t i=1; i<line.size(); ++i) {
            V3 a = line[i-1], b = line[i];
            float distance = len(b-a);
            if (part+1 < HighbankParts && cuts[part] <= s+distance) {
                V3 cut{lerp(a.xy(),b.xy(),float((cuts[part]-s)/distance)),108};
                parts[part].push_back(cut);
                parts[++part].push_back(cut);
            }
            s += distance;
            parts[part].emplace_back(b.xy(),elevation(float(s)));
        }
        auto& hill = parts.back();
        hill = fillets({{900,-1800},{900,-2000},{1220,-2070},{1900,-2020},
                        {2270,-1900},{2640,-1610},{2740,-1280},{2740,-420}},140);
        liftPath(hill,[](float station) {
            return 36*(smooth(95,1350,station)-smooth(1425,2640,station));
        });
        return parts;
    }();
    return paths;
}

static float passTerrain(V2 p, float ground) {
    constexpr float reach = 12+65;
    static const auto nearby = [] {
        std::unordered_map<int,std::vector<Span>> cells;
        const auto& paths = ridgePaths();
        for (int r=0; r<int(paths.size()); ++r) {
            const auto& line = paths[r];
            for (int i=0; i+1<int(line.size()); ++i) {
                V2 a = line[i].xy(), b = line[i+1].xy();
                for (int y=cellCoord(std::min(a.y,b.y)-reach); y<=cellCoord(std::max(a.y,b.y)+reach); ++y)
                    for (int x=cellCoord(std::min(a.x,b.x)-reach); x<=cellCoord(std::max(a.x,b.x)+reach); ++x)
                        cells[cellKey(x,y)].push_back({r,i});
            }
        }
        return cells;
    }();
    auto it = nearby.find(cellKey(cellCoord(p.x),cellCoord(p.y)));
    if (it == nearby.end()) return ground;
    float best = reach*reach, deck = ground;
    for (Span span : it->second) {
        const auto& path = ridgePaths()[span.road];
        V3 a = path[span.segment], b = path[span.segment+1];
        V2 d = b.xy()-a.xy();
        float t = sat(dot(p-a.xy(),d)/len2(d));
        float squared = len2(p-(a.xy()+d*t));
        if (squared < best) {
            best = squared;
            deck = lerp(a.z,b.z,t);
        }
    }
    return lerp(deck,ground,smooth(12,reach,std::sqrt(best)));
}

static float bayHeight(float x) {
    return -24 + 30*smooth(650,1400,std::abs(x));
}

float terrainAt(V2 p) {
    if (waterAt(p)) return -10 - 8*sat((p.y-900)/300);
    if (p.y > -340) {
        if (std::abs(p.x) >= 1100 && std::abs(p.y) <= 9) return bayHeight(p.x);
        return 6 + districtRise(p);
    }
    float dx = (p.x+750)/1260, dy = (p.y+1550)/540;
    float ground = 6 + 78*sat(1-dx*dx-dy*dy);
    float bore = std::abs(p.y+1450);
    if (bore < 75) {
        float blend = smooth(16,75,bore);
        bool covered = p.x >= -1750 && p.x <= 250;
        float face = covered ? std::max(ground,36.f) : 6.f;
        ground = lerp(face,ground,blend);
    }
    return passTerrain(p,ground);
}

// Only authored endpoints can join roads. Overlapping interiors never create a junction.
int roadNode(City& city, V3 point) {
    for (int i=0; i<int(city.nodes.size()); ++i) {
        if (len2(city.nodes[i].p-point) == 0) return i;
    }
    Junction& node = city.nodes.emplace_back();
    node.p = point;
    node.id = "S(" + std::to_string(int(point.x)) + "," + std::to_string(int(point.y)) + ")";
    return int(city.nodes.size())-1;
}

Road& addRoad(City& city, std::string_view name, Street kind, Deck deck, std::vector<V3> path) {
    Road& road = city.roads.emplace_back();
    road.name = name;
    road.a = roadNode(city,path.front());
    road.b = roadNode(city,path.back());
    road.kind = kind;
    road.deck = deck;
    road.path = std::move(path);
    switch (kind) {
        case Street::Local:
            road.halfWidth = 3.05f;
            road.limit = 40/3.6f;
            break;
        case Street::Avenue:
            road.halfWidth = 8;
            road.lanes = 2;
            road.limit = 50/3.6f;
            break;
        case Street::Express:
            road.halfWidth = Road::expressWidth;
            road.lanes = 2;
            road.limit = 90/3.6f;
            break;
        case Street::Ramp:
            road.halfWidth = 3.775f;
            road.oneWay = true;
            road.limit = 50/3.6f;
            break;
        case Street::Ridge:
            road.halfWidth = 3.5f;
            road.limit = 60/3.6f;
            break;
        case Street::Track:
            road.halfWidth = 6;
            road.oneWay = true;
            road.lanes = 2;
            road.limit = 160/3.6f;
            break;
    }
    return road;
}

Road& street(City& city, V2 a, V2 b, std::string_view name, Street kind) {
    std::vector<V3> path{{a,6}};
    straightTo(path,{b,6});
    return addRoad(city,name,kind,Deck::Ground,std::move(path));
}

void greenWave(Junction& node, float distance) {
    node.signal = true;
    node.phase = distance/15;
}

static std::string_view spineName(float x) {
    return x < 0 ? "Quay Boulevard" : "Foundry Avenue";
}

static std::string_view feederName(float x) {
    return x < 0 ? "Crown Approach" : "Helix Approach";
}

static std::string_view columnName(int x) {
    switch (x) {
        case -900: return "Shore Street";
        case -1050: return "Salt Lane";
        case -1100: return "Glass Street";
        case -1200: return "Mooring Street";
        case -1300: return "Exchange Road";
        case -1350: return "Slip Street";
        case -1650: return "Net Lane";
        case -1700: return "Crest Road";
        case -1800: return "Winding Street";
        case -1900: return "Mint Street";
        case -1950: return "Tallow Lane";
        case -2100: return "Drift Street";
        case 900: return "Tideway";
        case 1200: return "Drydock Street";
        case 1800: return "Flint Street";
        case 2100: return "Survey Road";
        default: return spineName(float(x));
    }
}

static std::string_view rowName(int side, int y) {
    switch (y) {
        case -900: return "North Bank Boulevard";
        case -660: return side < 0 ? "Sterling Street" : "Orbital Road";
        case -420: return feederName(float(side));
        case -180: return side < 0 ? "Bourse Road" : "Campus Road";
        case 180: return side < 0 ? "Market Street" : "Freight Street";
        case 320: return "Wick Street";
        case 460: return side < 0 ? "Ballast Road" : "Rivet Street";
        case 600: return "Lantern Road";
        case 740: return side < 0 ? "Ropewalk" : "Slipway Road";
        case 880: return "Mackerel Street";
        default: return side < 0 ? "Terminal Road" : "Port Road";
    }
}

static void streetGrid(City& city, int side, int top, int bottom, int dx, int dy) {
    for (int y=top; y<=bottom; y+=dy) {
        for (int column=900; column<=2100; column+=dx) {
            V2 p{float(side*column),float(y)};
            if (column < 2100) {
                Street kind = y == -900 || y == -420 ? Street::Avenue : Street::Local;
                street(city,p,p+V2{float(side*dx),0},rowName(side,y),kind);
            }
            if (y < bottom) {
                Street kind = column == 1500 ? Street::Avenue : Street::Local;
                street(city,p,p+V2{0,float(dy)},columnName(side*column),kind);
            }
        }
    }
}

static void surfaceLinks(City& city, float side) {
    float x = side*1500;
    for (float crossing : {side*900,side*2100}) {
        street(city,{crossing,-180},{crossing,180},columnName(int(crossing)));
    }
    street(city,{x,-180},{x,0},spineName(x),Street::Avenue);
    street(city,{x,0},{x,180},spineName(x),Street::Avenue);

    float start = 1020;
    if (side < 0) {
        street(city,{x,start},{x,1100},spineName(x),Street::Avenue);
        start = 1100;
    }
    for (float y : {1275,1425,1700}) {
        street(city,{x,start},{x,y},spineName(x),Street::Avenue);
        start = y;
    }
    for (float y : {-900,-420,0,180,460,740,1020})
        greenWave(city.nodes[roadNode(city,{x,y,6})],1020-y);

    start = side*2100;
    for (float end : {side*2525,side*2675,side*2900}) {
        street(city,{start,-420},{end,-420},feederName(x),Street::Avenue);
        start = end;
    }
    auto coast = fillets({{side*2900,-420},{side*2900,2200},{side*2200,2200},{x,1950},{x,1700}},140);
    addRoad(city,side < 0 ? "Outer Quay Road" : "Kiln Coast Road",Street::Avenue,Deck::Ground,std::move(coast));
}

static void cityStreets(City& city) {
    streetGrid(city,-1,-900,-180,200,240);
    streetGrid(city, 1,-900,-180,300,240);
    streetGrid(city,-1,180,1020,150,140);
    streetGrid(city, 1,180,1020,300,280);
    street(city,{-900,-900},{900,-900},rowName(0,-900),Street::Avenue);
    surfaceLinks(city,-1);
    surfaceLinks(city,1);
    for (float x : {900,1500}) {
        bool spine = x == 1500;
        auto name = spine ? spineName(x) : "Station Road";
        auto kind = spine ? Street::Avenue : Street::Local;
        street(city,{x,-900},{x,-1150},name,kind);
        street(city,{x,-1150},{x,-1800},name,kind);
    }
    street(city,{900,-1150},{1500,-1150},"Platform Street");
    street(city,{900,-1800},{1500,-1800},"Gantry Road");
}

// The first seawall still follows the natural edge of the inner harbor.
// Keep the water to the right on the clockwise run from the market to Helix.
static void innerHarbor(City& city) {
    auto shore = [&](std::initializer_list<V2> points, float radius) {
        addRoad(city,"Tidemark Drive",Street::Avenue,Deck::Ground,fillets(points,radius));
    };
    shore({{-900,180},{-746,180},{-746,-180}},88);
    street(city,{-900,-180},{-746,-180},"Bourse Road");
    shore({{-746,-180},{-746,-309},{-440,-765},{-197,-765},{-42,-812},
           {137,-812},{323,-758},{468,-758},{786,-418},{786,-180}},152);
    street(city,{786,-180},{900,-180},"Campus Road");
    shore({{786,-180},{786,180},{900,180}},71);
}

// Keep the longer run under its original ID unless the start must retain it.
// Compare stations since curves sample more densely than straights.
Junction& splitStreet(City& city, V3 p, bool keepStart) {
    int node = roadNode(city,p);
    for (Road& road : city.roads) {
        auto cut = tangentVertex(road.path,p);
        if (cut==road.path.end() || cut+1==road.path.end()) continue;
        std::vector<V3> connector;
        if (!keepStart && horizontalLength({road.path.begin(),cut+1}) < horizontalLength({cut,road.path.end()})) {
            connector.assign(road.path.begin(),cut+1);
            road.path.erase(road.path.begin(),cut);
            road.a = node;
        } else {
            connector.assign(cut,road.path.end());
            road.path.erase(cut+1,road.path.end());
            road.b = node;
        }
        // Appending may relocate the host road and its name.
        std::string name = road.name;
        addRoad(city,name,road.kind,road.deck,std::move(connector));
        return city.nodes[node];
    }
    assert(false && "Street junction must be on its host tangent");
    return city.nodes[node];
}

// Old rail and service rights of way survive outside the later survey grid.
// Each has its own curvature and independent connections back to the main streets.
static void serviceRoads(City& city) {
    auto bend = [&](std::string_view name, std::initializer_list<V2> points, float radius) {
        addRoad(city,name,Street::Local,Deck::Ground,fillets(points,radius));
    };
    bend("Cinder Cut",{{-2100,-180},{-2240,-180},{-2420,-45},{-2420,180}},80);
    street(city,{-2420,180},{-2100,180},"Market Street");
    bend("Cinder Cut",{{-2420,180},{-2420,274},{-2315,460},{-2100,460}},92);
    bend("Winch Road",{{-2100,740},{-2235,740},{-2370,892},{-2370,1070},
                       {-2050,1530},{-1880,1700},{-1500,1700}},108);

    bend("Carriage Way",{{1500,-1800},{2040,-1800},{2340,-1530},{2340,-1150}},173);
    bend("Carriage Way",{{2340,-1150},{2340,-900},{2100,-900}},145);
    bend("Platform Street",{{1500,-1150},{1730,-1150},{1885,-1250},{2070,-1250},
                             {2218,-1150},{2340,-1150}},112);
    bend("Temper Road",{{2100,180},{2260,180},{2400,325},{2400,510},
                         {2240,740},{2100,740}},105);
    bend("Cold Store Way",{{900,1020},{900,1350},{830,1460},{830,1590},
                            {1040,1680},{1170,1680},{1320,1700},{1500,1700}},75);
    bend("Ballast Loop",{{2100,1020},{2250,1020},{2395,1200},{2395,1440},
                          {2100,1760},{1890,1760},{1745,1700},{1500,1700}},115);

    splitStreet(city,{-2900,390,6});
    splitStreet(city,{1980,1760,6});
    splitStreet(city,{430,-900,6});
    splitStreet(city,{2900,85,6});
    splitStreet(city,{-1790,1700,6});
    splitStreet(city,{2740,-420,6});

    bend("Capstan Road",{{-2900,390},{-2770,390},{-2570,180},{-2420,180}},90);
    bend("Millrace Way",{{1800,1020},{1800,1130},{1980,1270},{1980,1760}},96);
    bend("Switchyard Road",{{430,-900},{430,-990},{660,-1150},{900,-1150}},83);
    bend("Anneal Street",{{2100,-180},{2270,-180},{2510,85},{2900,85}},105);
    bend("Hawser Lane",{{-1950,1020},{-1950,1110},{-2040,1220},
                        {-2040,1440},{-1790,1590},{-1790,1700}},82);
    addRoad(city,"Signal Hill Road",Street::Ridge,Deck::Ground,ridgePaths().back());
}

static void ferryTerminal(City& city) {
    V2 merge{-1088,1100};
    street(city,{-1500,1100},merge,"Ferry Street");
    street(city,merge,{-900,1100},"Ferry Street");
    street(city,{-900,1100},{-900,1020},"Ferry Street");

    std::vector<V3> apron{{-1160,1110,6}};
    straightTo(apron,{-1128,1110,6});
    for (int i=1; i<=20; ++i) {
        float t = i/20.f;
        apron.emplace_back(-1128+40*t,1110-10*smooth(0,1,t),6);
    }
    Road& road = addRoad(city,"West Quay Garage",Street::Local,Deck::Ground,std::move(apron));
    road.halfWidth = 4;
    road.limit = 15/3.6f;
    city.nodes[road.a].id = "G";
    city.garage = {road.path.front(),0,int(city.roads.size())-1};
}

static void breakwater(City& city) {
    for (float side : {-1,1}) {
        auto loop = fillets({{0,1000},{300*side,1000},{300*side,1700},{0,1700}},70);
        addRoad(city,"Seawall",Street::Local,Deck::Ground,std::move(loop));
    }
    street(city,{0,1000},{0,1275},"Breakwater Avenue",Street::Avenue);
    street(city,{0,1275},{0,1425},"Breakwater Avenue",Street::Avenue);
    street(city,{0,1425},{0,1700},"Breakwater Avenue",Street::Avenue);
}

static void mountainPass(City& city) {
    const auto& parts = ridgePaths();
    constexpr std::string_view ids[] = {"P.W","P.PullIn","P.View","P.PullOut","P.E"};
    for (std::size_t i=0; i<HighbankParts; ++i) {
        Road& road = addRoad(city,"Highbank Pass",Street::Ridge,Deck::Ground,parts[i]);
        road.levelShoulder = i==1 || i==2;
        city.nodes[road.a].id = ids[i];
        city.nodes[road.b].id = ids[i+1];
    }
    V3 start = parts[1].front(), end = parts[2].back();
    std::vector<V3> turnout;
    for (int s=0; s<=128; s+=2) {
        float offset = 7*smooth(0,44,float(std::min(s,128-s)));
        turnout.push_back(lerp(start,end,s/128.f)+V3{0,offset,0});
    }
    turnout.back() = end;
    Road& overlook = addRoad(city,"Highbank Overlook",Street::Local,Deck::Ground,std::move(turnout));
    overlook.halfWidth = 3.5f;
    overlook.oneWay = true;
    overlook.limit = 20/3.6f;
}

static void bayCrossing(City& city) {
    constexpr int portals[] = {-1500,-1100,1100,1500};
    constexpr std::string_view ids[] = {"M.W","M.PW","M.PE","M.E"};
    for (int i=0; i<3; ++i) {
        std::vector<V3> path;
        for (int x=portals[i]; x<=portals[i+1]; x+=2)
            path.emplace_back(float(x),0,bayHeight(float(x)));
        Deck deck = i == 1 ? Deck::Tunnel : Deck::Cutting;
        Road& road = addRoad(city,"Bay Tunnel",Street::Avenue,deck,std::move(path));
        road.limit = 70/3.6f;
        city.nodes[road.a].id = ids[i];
        city.nodes[road.b].id = ids[i+1];
    }
}

static void highBridge(City& city) {
    constexpr std::string_view ids[] = {"B.HE","B.HC","B.HW"};
    for (int i=0; i<2; ++i) {
        std::vector<V3> path;
        for (int step=0; step<=200; ++step) {
            float x = -350 - 400*i - 2*step;
            float wave = std::sin(Pi*(x+1150)/800);
            float lift = smooth(0,400,400-std::abs(x+750));
            path.emplace_back(x,1350-32*wave*wave,16+20*lift);
        }
        Road& road = addRoad(city,"High Bridge",Street::Express,Deck::HighBridge,std::move(path));
        city.nodes[road.a].id = ids[i];
        city.nodes[road.b].id = ids[i+1];
    }
}

static void bypass(City& city) {
    auto section = [&](std::initializer_list<V2> controls, std::string_view a, std::string_view b,
                       Deck deck=Deck::Viaduct, std::string_view name="Sable Bypass") -> Road& {
        Road& road = addRoad(city,name,Street::Express,deck,fillets(controls,500,16));
        city.nodes[road.a].id = a;
        city.nodes[road.b].id = b;
        return road;
    };
    auto rolling = [](Road& road) {
        auto& path = road.path;
        // Keep the full ramp overlap level, even between sampled vertices.
        tangentVertex(path,path.front()+unit(path[1]-path.front())*160);
        tangentVertex(path,path.back()+unit(path[path.size()-2]-path.back())*160);
        float length = float(horizontalLength(path));
        liftPath(path,[length](float s) {
            return 24*smooth(160,length/2,s)*smooth(160,length/2,length-s);
        });
    };
    section({{-1750,-1450},{250,-1450}},"B.NW","B.NE",Deck::Tunnel,"Northline Tunnel");
    section({{250,-1450},{2600,-1450},{2600,-770}},"B.NE","ERoff");
    section({{2600,-770},{2600,-70}},"ERoff","ELoff");
    rolling(section({{2600,-70},{2600,1350},{1850,1350}},"ELoff","KLoff"));
    section({{1850,1350},{1150,1350}},"KLoff","B.LE");
    section({{1150,1350},{350,1350}},"B.LE","B.LW",Deck::LowBridge,"Low Span");
    section({{350,1350},{-350,1350}},"B.LW","B.HE");
    highBridge(city);
    section({{-1150,1350},{-1850,1350}},"B.HW","QRoff");
    rolling(section({{-1850,1350},{-2600,1350},{-2600,-70}},"QRoff","WLoff"));
    section({{-2600,-70},{-2600,-770}},"WLoff","WRoff");
    section({{-2600,-770},{-2600,-1450},{-1750,-1450}},"WRoff","B.NW");
}

static void diamondRamp(City& city, std::string_view name, V2 center, V2 along,
                        bool exit, float (*elevation)(float)) {
    V2 fork = center+along*(exit ? -350.f : 350.f);
    std::vector<V3> path;
    for (int i=0; i<=175; ++i) {
        float s = float(2*i);
        // Align to the outer lane inside the shared paved fork. At 75 m
        // the ramp's inside shoulder has cleared the expressway edge.
        float outer = (1 + 0.8f + 1.5f*3.66f)*smooth(0,48,s);
        float offset = lerp(outer,75.f,smooth(0,350,s));
        V2 point = lerp(fork,center,s/350)+right(along)*offset;
        path.emplace_back(point,elevation(s));
    }
    if (!exit) std::reverse(path.begin(),path.end());
    addRoad(city,name,Street::Ramp,Deck::Viaduct,std::move(path));
}

// Opposite exits and entries share a mainline node. Keep each full ramp ID on its
// directional edge, even where the junction itself is named for a bridge abutment.
void diamond(City& city, std::string_view id, V2 center, V2 axis, float (*elevation)(float)) {
    for (float side : {1,-1}) {
        V2 along = axis*side, across = right(along);
        V2 terminal = center+across*75;
        std::string arm = std::string(id)+(side>0 ? "R" : "L");
        Junction& node = city.nodes[roadNode(city,{terminal,6})];
        node.id = arm;
        float distance = axis.x == 0 ? terminal.x-center.x+75 : 1020-terminal.y;
        if (id == "I") distance = 1425-terminal.y;
        greenWave(node,distance);
        diamondRamp(city,arm+"off",center,along,true,elevation);
        diamondRamp(city,arm+"on",center,along,false,elevation);
    }
}

static void foundryDiamond(City& city) {
    splitStreet(city,{1150,-1450,16}).id = "NRoff";
    splitStreet(city,{1850,-1450,16}).id = "NLoff";
    splitStreet(city,{1500,-1375,6});
    splitStreet(city,{1500,-1525,6});
    diamond(city,"N",{1500,-1450},{1,0});
}

// Keep turns and signals on the surface streets and carry both lanes
// at full width across each straight seam with the viaduct.
void expressApproach(City& city, std::string_view name, V2 a, V2 b) {
    street(city,a,b,name,Street::Avenue).halfWidth = Road::expressWidth;
}

static void transbayExpressway(City& city) {
    constexpr std::string_view name = "Transbay Expressway";
    constexpr V2 west{-2410,-420}, east{2430,-420};
    greenWave(splitStreet(city,{west,6}),265);
    greenWave(splitStreet(city,{east,6}),-95);

    auto path = fillets({{-2410,-496},{-2410,-818},{-2010,-818}},240);
    auto extend = [&](const std::vector<V3>& next) {
        path.insert(path.end(),next.begin()+1,next.end());
    };
    extend(fillets({{-2010,-818},{-1190,-818},{-670,-360},{-310,-360},{95,-600},
                    {390,-600},{1010,-305},{1435,-305},{1935,-800},{2177,-800}},500));
    extend(fillets({{2177,-800},{2430,-800},{2430,-484}},240));
    float length = float(horizontalLength(path));
    liftPath(path,[length](float s) {
        float u = std::min(s,length-s);
        return 17*smooth(0,520,u) + 15*smooth(1150,1740,u)
             - 12*smooth(1820,2490,u) + 8*smooth(2540,length/2,u);
    });
    expressApproach(city,name,west,path.front().xy());
    expressApproach(city,name,path.back().xy(),east);
    addRoad(city,name,Street::Express,Deck::Viaduct,std::move(path));
}

// Fraction of the climb on a constant grade with parabolic vertical curves
// at both ends. The eased sections each contribute half their run.
float gradeFraction(float s, float run, float ease) {
    s = clamp(s,0,run);
    float effective = run-ease;
    if (s < ease) return s*s/(2*ease)/effective;
    if (s > effective) return (effective-(run-s)*(run-s)/(2*ease))/effective;
    return (s-ease/2)/effective;
}

static void kilnExpressway(City& city) {
    constexpr std::string_view name = "Kiln Expressway";
    constexpr V2 station{1030,-1800}, coast{2340,2200};
    constexpr V2 northFork{1640,-170}, southFork{1640,530};
    greenWave(splitStreet(city,{station,6}),0);
    greenWave(splitStreet(city,{coast,6}),0);
    splitStreet(city,{1565,180,6});
    splitStreet(city,{1715,180,6});

    auto north = fillets({{1030,-1748},{1030,-1340},{1640,-920},northFork},360);
    auto south = fillets({southFork,{1640,845},{1920,1170},{1920,1500},{2340,1910},{2340,2148}},360,22);
    liftPath(north,[length=float(horizontalLength(north))](float s) {
        return 22*gradeFraction(s,330,55) + 10*smooth(360,980,s)
             - 16*gradeFraction(s-length+340,340,64);
    });
    liftPath(south,[length=float(horizontalLength(south))](float s) {
        return 9*smooth(100,745,s) - 25*gradeFraction(s-length+457,457,60);
    });
    north.back().z = 22;
    south.back().z = 6;
    expressApproach(city,name,station,north.front().xy());
    expressApproach(city,name,south.back().xy(),coast);
    addRoad(city,name,Street::Express,Deck::Viaduct,std::move(north));
    Road& freight = addRoad(city,name,Street::Express,Deck::Viaduct,fillets({northFork,southFork},360,22));
    city.nodes[freight.a].id = "FRoff";
    city.nodes[freight.b].id = "FLoff";
    addRoad(city,name,Street::Express,Deck::Viaduct,std::move(south));
    diamond(city,"F",{1640,180},{0,1},[](float s) {
        return 6+16*gradeFraction(350-s,275,50);
    });
}

// The two east-west crossings meet the side viaducts on level tangents.
static constexpr V3 GalleryWest{-1200,-760,90}, GalleryEast{1200,-760,90};
static constexpr V3 SoundingWest{-1200,980,70}, SoundingEast{1200,980,70};

static void eastLifts(City& city) {
    for (bool north : {true,false}) {
        const V2 toe = north ? V2{2100,460} : V2{2340,-1150};
        const V2 start = north ? V2{2160,460} : V2{2482,-1150};
        const V3 end = north ? GalleryEast : SoundingEast;
        const std::string_view name = north ? "Rivet Viaduct" : "Carriage Flyover";
        greenWave(city.nodes[roadNode(city,{toe,6})],0);
        expressApproach(city,name,toe,start);
        auto path = north
            ? fillets({start,{2865,460},{2865,-840},{1500,-840},{1310,-760},end.xy()},480)
            : fillets({start,{3150,-1150},{3150,980},end.xy()},500);
        liftPath(path,[north,length=float(horizontalLength(path))](float s) {
            // Rivet steps over Temper, then under Sable before climbing.
            if (north) return 8.6f*gradeFraction(s-8,225,65) + 75.4f*gradeFraction(s-500,length-550,175);
            // Keep the south toe below Sable, then clear Signal Hill Road.
            return 13*gradeFraction(s-20,345,65) + 51*gradeFraction(s-365,length-415,180);
        });
        path.back() = end;
        addRoad(city,name,Street::Express,Deck::Viaduct,std::move(path));
    }
}

// Follow the existing grade and sampling of Highbank Pass at each landing.
static V3 highbankLanding(V2 point) {
    const auto& pass = ridgePaths().front();
    auto nearest = std::min_element(pass.begin(),pass.end(),[point](V3 a, V3 b) {
        return len2(a.xy()-point) < len2(b.xy()-point);
    });
    assert(len2(nearest->xy()-point) < 1);
    return *nearest;
}

// Paired reverse curves shift a ramp clear of the mainline and restore its
// heading before the first bend. Build from the fork even for entering ramps.
std::vector<V3> rampFork(V3 fork, V2 along, float shift, int steps) {
    constexpr float radius = 185;
    const V2 across = right(along)*std::copysign(1.f,shift);
    const float width = std::abs(shift);
    const float angle = std::acos(1-width/(2*radius));
    std::vector<V3> path{fork};
    for (int i=1; i<=2*steps; ++i) {
        float a = angle*std::min(i,2*steps-i)/steps;
        float x = radius*std::sin(a), y = radius*(1-std::cos(a));
        if (i>steps) {
            x = 2*radius*std::sin(angle)-x;
            y = width-y;
        }
        path.emplace_back(fork.xy()+along*x+across*y,fork.z);
    }
    return path;
}

static void westLantern(City& city) {
    const V3 hillOn = highbankLanding({-2293,-1630}), hillOff = highbankLanding({-2037,-1630});
    constexpr V3 coastOff{-2900,1610,6}, coastOn{-2900,1940,6};
    // Retain the original road and its station origin up to the first signal.
    // The second cut leaves the longer continuation in the first appended slot.
    auto landings = [&](V3 first, V3 second) {
        greenWave(splitStreet(city,first,true),0);
        greenWave(splitStreet(city,second),0);
    };
    landings(hillOn,hillOff);
    landings(coastOff,coastOn);

    constexpr V3 north{-1570,-760,106}, middle{-2483,300,122}, south{-1410,980,70};
    auto mainline = [&](std::vector<V3> path) {
        addRoad(city,"West Lantern Viaduct",Street::Express,Deck::Viaduct,std::move(path));
    };
    auto first = fillets({GalleryWest.xy(),north.xy()},520,GalleryWest.z);
    liftPath(first,[](float s) { return 16*gradeFraction(s,370,70); });
    first.back() = north;
    mainline(std::move(first));

    // Grade the entire bend continuously before cutting at the crest.
    auto center = fillets({north.xy(),{middle.x,north.y},{middle.x,south.y},south.xy()},520,north.z);
    liftPath(center,[length=float(horizontalLength(center))](float s) {
        return 16*gradeFraction(s-280,1180,150) - 52*gradeFraction(s-1860,length-1860-215,180);
    });
    center.back() = south;
    auto cut = tangentVertex(center,middle);
    assert(cut!=center.end());
    std::vector<V3> last(cut,center.end());
    center.erase(cut+1,center.end());
    mainline(std::move(center));
    mainline(fillets({south.xy(),SoundingWest.xy()},520,south.z));

    // Leave 88 m level at each fork and 40 m at each surface signal.
    auto ramp = [&](std::string_view name, bool entering, V3 landing, std::vector<V3> path,
                    const std::vector<V3>& tail, auto profile) {
        path.insert(path.end(),tail.begin()+1,tail.end());
        float length = float(horizontalLength(path));
        liftPath(path,[&](float s) { return profile(s,length); });
        // roadNode joins exact positions, including the sampled pass elevation.
        path.back() = landing;
        if (entering) std::reverse(path.begin(),path.end());
        addRoad(city,name,Street::Ramp,Deck::Viaduct,std::move(path));
    };
    for (bool entering : {true,false}) {
        const V3 end = entering ? hillOn : hillOff;
        auto path = rampFork(north,{-1,0},entering ? -56 : 98,54);
        V2 start = path.back().xy();
        auto tail = fillets({start,{end.x,start.y},end.xy()},entering ? 225 : 190,north.z);
        ramp(entering ? "Highbank Rise" : "Highbank Descent",entering,end,std::move(path),tail,
             [=](float s, float length) {
                 // The entry ducks under the viaduct before meeting the pass.
                 if (entering) return -20*gradeFraction(s-88,480,80)
                                    + (end.z-north.z+20)*gradeFraction(s-650,length-690,95);
                 return (end.z-north.z)*gradeFraction(s-88,length-128,90);
             });
    }
    for (bool entering : {true,false}) {
        const V3 end = entering ? coastOn : coastOff;
        auto path = rampFork(south,{-1,0},entering ? -65 : 56,54);
        V2 start = path.back().xy();
        auto tail = entering
            ? fillets({start,{-1880,start.y},{-1880,end.y},end.xy()},225,south.z)
            : fillets({start,{-2130,start.y},{-2460,end.y},end.xy()},270,south.z);
        ramp(entering ? "Outer Quay Rise" : "Outer Quay Descent",entering,end,std::move(path),tail,
             [=](float s, float length) {
                 if (entering) return (end.z-south.z)*gradeFraction(s-88,length-128,90);
                 return -30*gradeFraction(s-88,990,110) - 34*gradeFraction(s-1078,length-1118,95);
             });
    }
    mainline(std::move(last));

    const V3 lowOn = highbankLanding({-2900,-1624}), lowOff = highbankLanding({-2900,-1855});
    landings(lowOn,lowOff);
    for (bool entering : {true,false}) {
        const V3 end = entering ? lowOn : lowOff;
        auto path = rampFork(middle,{0,-1},entering ? -210 : 102,64);
        V2 start = path.back().xy();
        auto tail = fillets({start,{start.x,end.y},end.xy()},entering ? 190 : 490,middle.z);
        ramp(entering ? "Highbank Climb" : "Highbank Cut",entering,end,std::move(path),tail,
             [=](float s, float length) { return (end.z-middle.z)*gradeFraction(s-88,length-128,105); });
    }
}

static void upperCrossings(City& city) {
    for (bool south : {false,true}) {
        auto path = south
            ? fillets({SoundingWest.xy(),{-904,980},{-340,756},{85,756},{835,980},SoundingEast.xy()},650,SoundingWest.z)
            : fillets({GalleryWest.xy(),{-900,-760},{-425,-986},{85,-986},{815,-760},GalleryEast.xy()},680,GalleryWest.z);
        const float length = float(horizontalLength(path));
        const float mid = south ? 1340 : length*.5f;
        liftPath(path,[=](float s) {
            if (south) return 41*(gradeFraction(s-245,mid-245,205)-gradeFraction(s-mid,length-mid-64,213));
            return 44*(gradeFraction(s-95,mid-95,245)-gradeFraction(s-mid,length-mid-95,245));
        });
        Road& road = addRoad(city,south ? "Sounding Bridge" : "Crown Gallery",
                             Street::Express,Deck::Viaduct,std::move(path));
        road.limit = 130/3.6f;
        city.nodes[road.a].id = south ? "Sounding.W" : "Gallery.W";
        city.nodes[road.b].id = south ? "Sounding.E" : "Gallery.E";
    }
}

static void crownTerrace(City& city) {
    constexpr V3 gate{-1964,-100,44};
    auto arm = [&](std::string_view name, std::initializer_list<V2> axis, float radius, float run, float ease) {
        auto path = fillets(axis,radius);
        liftPath(path,[=](float s) { return (gate.z-6)*gradeFraction(s-18,run,ease); });
        path.back() = gate;
        addRoad(city,name,Street::Avenue,Deck::Viaduct,std::move(path)).limit = 70/3.6f;
    };
    arm("Crown Terrace",{{-2100,320},{-2345,320},{-2345,-100},gate.xy()},198,807,100);
    arm("Crown Terrace",{{-1700,-900},{-1700,-1110},{-1160,-1110},{-1160,-100},gate.xy()},185,795,95);
    arm("Mint Incline",{{-2100,-900},{-2410,-900},{-2410,-1280},{-1946,-1280},
                        {-1946,-398},{-1964,-264},gate.xy()},185,880,110);
}

static void lanternTerrace(City& city) {
    constexpr V3 wick{-1425,242,52}, market{-1425,678,52};
    constexpr std::string_view north = "Wick Terrace", south = "Ladle Viaduct";

    // Leave the first 20 m level on each street and level out before both elevated junctions.
    auto arm = [&](std::string_view name, V2 start, float turnX, V3 end,
                   float radius, float run, float ease) {
        auto path = fillets({start,{turnX,start.y},{turnX,end.y},end.xy()},radius);
        liftPath(path,[=](float s) { return (end.z-6)*gradeFraction(s-20,run,ease); });
        path.back() = end;
        addRoad(city,name,Street::Avenue,Deck::Viaduct,std::move(path)).limit = 80/3.6f;
    };
    arm(north,{-2100,600},-2460,wick,168,892,110);
    arm(north,{-900,1020},-680,wick,165,1020,130);
    // The shorter vertical curve gives the first bend clearance over Winch Road.
    arm(south,{-2100,1020},-2490,market,170,796,50);
    arm(south,{-900,320},-715,market,162,882,100);

    addRoad(city,"Coach Exchange",Street::Avenue,Deck::Viaduct,
            fillets({wick.xy(),market.xy()},160,wick.z)).limit = 70/3.6f;
}

// The short turn off Tideway follows the quay before the long sweep over the freight yards.
static void foundryViaduct(City& city) {
    constexpr V3 junction{1570,846,41};
    auto arm = [&](std::string_view name, std::vector<V3> path, float speed) {
        path.back() = junction;
        addRoad(city,name,Street::Avenue,Deck::Viaduct,std::move(path)).limit = speed/3.6f;
    };

    auto quay = fillets({{900,460},{792,460},{792,600}},88);
    auto sweep = fillets({{792,600},{792,junction.y},junction.xy()},220);
    quay.insert(quay.end(),sweep.begin()+1,sweep.end());
    liftPath(quay,[](float s) { return 35*gradeFraction(s-20,786,78); });
    arm("Claybank Viaduct",std::move(quay),70);

    auto dock = fillets({{1200,1020},{1200,1220},{junction.x,1220},junction.xy()},170);
    liftPath(dock,[](float s) { return 35*gradeFraction(s-24,712,80); });
    arm("Return Yard Road",std::move(dock),75);

    // Thread the gap above Ballast Loop and below Sable, then rise over Kiln.
    auto yard = fillets({{2100,1020},{2100,1204},{2300,1204},{2450,1150},{2500,1150}},160);
    auto bend = fillets({{2500,1150},{2800,1150},{2800,650},{2460,650},{2090,junction.y},junction.xy()},240);
    yard.insert(yard.end(),bend.begin()+1,bend.end());
    liftPath(yard,[length=float(horizontalLength(yard))](float s) {
        return 13.5f*gradeFraction(s-24,316,80) + 21.5f*gradeFraction(s-length+806,600,110);
    });
    arm("Claybank Viaduct",std::move(yard),80);
}

static void helixViaduct(City& city) {
    constexpr V3 campus{2210,-225,19.5f}, gantry{1800,-1704,44};
    constexpr std::string_view gauge = "Gauge Viaduct";
    auto arm = [&](std::string_view name, V3 landing, std::initializer_list<V2> axis, float radius,
                   float run, float ease) {
        auto path = fillets(axis,radius);
        liftPath(path,[=](float s) { return (landing.z-6)*gradeFraction(s-22,run,ease); });
        path.back() = landing;
        // Measure the 38 m pier spacing from the elevated junction on every arm.
        std::reverse(path.begin(),path.end());
        addRoad(city,name,Street::Avenue,Deck::Viaduct,std::move(path)).limit = 70/3.6f;
    };
    arm(gauge,campus,{{2430,-420},{2430,-225},campus.xy()},162,298,66);
    arm("Orbital Rise",campus,{{2100,-660},{2380,-660},{2210,-283},campus.xy()},162,310,68);
    arm(gauge,gantry,{{2100,-900},{2100,-960},{2116,-1060},{2116,-1704},gantry.xy()},240,730,90);
    arm("Flint Rise",gantry,{{1800,-900},gantry.xy()},220,716,80);

    // Crest above Transbay, then pass under Crown Gallery on the run to Gantry.
    auto path = fillets({campus.xy(),{2130,-225},{1940,-253},{1136,-253},
                         {1136,-1704},gantry.xy()},302,campus.z);
    liftPath(path,[=,length=float(horizontalLength(path))](float s) {
        constexpr float crest = 60;
        return (crest-campus.z)*gradeFraction(s-35,840,125)
             - (crest-gantry.z)*gradeFraction(s-1240,length-1290,170);
    });
    path.back() = gantry;
    addRoad(city,gauge,Street::Avenue,Deck::Viaduct,std::move(path)).limit = 90/3.6f;
}

static void outerBight(City& city) {
    constexpr std::string_view name = "Gate Aqueduct";
    constexpr V3 gate{-935,2237,48};
    auto arm = [&](std::string_view label, std::vector<V3> path, float speed) {
        path.back() = gate;
        addRoad(city,label,Street::Avenue,Deck::Viaduct,std::move(path)).limit = speed/3.6f;
    };

    auto west = fillets({{-1790,1700},{-1790,gate.y},gate.xy()},405);
    liftPath(west,[](float s) { return 42*gradeFraction(s-24,840,104); });
    arm(name,std::move(west),90);

    // End the abutment on the island, then ease the grade over the ferry basin.
    auto island = fillets({{0,1700},{0,1930},{gate.x,1930},gate.xy()},200);
    liftPath(island,[](float s) {
        return 14*gradeFraction(s-20,300,60) + 28*gradeFraction(s-410,800,160);
    });
    arm("Sluice Rise",std::move(island),80);

    // Station the long span from the gate so the ferry passes between
    // paired piers on both sides of its circuit.
    auto east = fillets({gate.xy(),{1980,gate.y},{1980,1760}},380,gate.z);
    liftPath(east,[length=float(horizontalLength(east))](float s) {
        return 40*gradeFraction(s-140,1180,215) - 82*gradeFraction(s-1540,length-1564,122);
    });
    east.back() = {1980,1760,6};
    addRoad(city,name,Street::Avenue,Deck::Viaduct,std::move(east)).limit = 100/3.6f;
}

static void sterlingExchange(City& city) {
    for (bool entering : {true,false}) {
        const V3 landing{-900,entering ? -420.f : -660.f,6};
        auto path = rampFork(GalleryEast,{-1,0},entering ? -72 : 68,54);
        const V2 start = path.back().xy();
        auto tail = entering
            ? fillets({start,{704,start.y},{404,-560},{-530,-560},{-808,-420},landing.xy()},235,GalleryEast.z)
            : fillets({start,{830,start.y},{390,-700},{-85,-660},landing.xy()},445,GalleryEast.z);
        path.insert(path.end(),tail.begin()+1,tail.end());

        // Gain 12 m early to clear Tidemark. Keep 27 m level at Shore and 88 m at the fork.
        const float length = float(horizontalLength(path));
        liftPath(path,[=](float s) {
            const float run = length-s-27;
            return 72*gradeFraction(run,length-115,75) + 12*gradeFraction(run,565,70) - 84;
        });
        path.back() = landing;
        if (entering) std::reverse(path.begin(),path.end());
        addRoad(city,entering ? "Exchange Rise" : "Sterling Descent",
                Street::Ramp,Deck::Viaduct,std::move(path)).limit = 80/3.6f;
        greenWave(city.nodes[roadNode(city,landing)],0);
    }
}

static void highbankExchange(City& city) {
    constexpr std::string_view name = "Venn Viaduct";
    constexpr V2 toe{-2900,-420}, start{-3066,-576}, end{-1900,-960};

    // Turn at street speed beyond the foot of Highbank Pass. Keep the
    // full width and a level tangent through each change of deck.
    auto approach = fillets({toe,{start.x,toe.y},start},136);
    addRoad(city,name,Street::Avenue,Deck::Ground,std::move(approach)).halfWidth = Road::expressWidth;
    auto path = fillets({start,{start.x,-1870},{-1750,-1870}},325);
    const float north = float(horizontalLength(path));
    auto extend = [&](std::initializer_list<V2> axis, float radius) {
        auto tail = fillets(axis,radius);
        path.insert(path.end(),tail.begin()+1,tail.end());
    };

    // The diagonal threads the Crown and Sterling skywalk landings.
    constexpr V2 east{-810,-765}, west{-2250,-494};
    extend({path.back().xy(),{east.x,-1870},east,(east+west)*.5f},425);
    extend({path.back().xy(),west,{west.x,-1246},{end.x,-1246},end},173);
    liftPath(path,[=,length=float(horizontalLength(path))](float s) {
        // Take the steeper grades on the straights. Clear the upper pass,
        // then cross Mint Incline twice above and once below it.
        return 119*gradeFraction(s-12,north+25,80) + 12*gradeFraction(s-12,926,70)
             - 113*gradeFraction(s-north-1380,length-north-1400,95)
             - 18*gradeFraction(s-north-1670,1460,140);
    });
    path.back() = {end,6};
    addRoad(city,name,Street::Express,Deck::Viaduct,std::move(path));
    expressApproach(city,name,end,{end.x,-900});
}

// The line of headlights led evacuees to the Northline railway depot.
// Swing past the Highbank beacon, then aim the descent toward the Helix labs.
static void beaconLine(City& city) {
    constexpr V3 west{-1670,-1260,164}, east{1400,-1345,158};
    auto path = fillets({west.xy(),{-1150,west.y},{-140,-1840},{280,-1840},
                         {980,east.y},east.xy()},620,west.z);
    liftPath(path,[length=float(horizontalLength(path))](float s) {
        constexpr float summit = 205, crest = 1812, level = 72;
        return (summit-west.z)*gradeFraction(s-level,crest-level,330)
             - (summit-east.z)*gradeFraction(s-crest,length-crest-level,330);
    });
    path.back() = east;
    Road& crossCity=addRoad(city,"Beacon Line",Street::Avenue,Deck::Viaduct,std::move(path));
    crossCity.limit = 110/3.6f;
    greenWave(city.nodes[crossCity.a],0);
    greenWave(city.nodes[crossCity.b],0);
}

// Saltglass Hotel couriers take the high road from Lantern Market to Kiln.
// The westbound lanes pass below the edge of the white Helix airship.
static void saltglassWay(City& city) {
    constexpr V3 west{-1600,400,128}, east{1560,504,120};
    auto path = fillets({west.xy(),{-1285,400},{-1005,195},{-750,195},{-175,326},
                         {300,326},{820,730},{1265,504},east.xy()},510,west.z);
    liftPath(path,[length=float(horizontalLength(path))](float s) {
        return 14*gradeFraction(s-52,504,140) - 19*gradeFraction(s-660,780,185)
             + 16*gradeFraction(s-1840,600,150) - 19*gradeFraction(s-2490,length-2542,172);
    });
    path.back() = east;
    Road& crossCity=addRoad(city,"Saltglass Way",Street::Avenue,Deck::Viaduct,std::move(path));
    crossCity.limit = 110/3.6f;
    greenWave(city.nodes[crossCity.a],0);
    greenWave(city.nodes[crossCity.b],0);
}

static void crownLift(City& city) {
    constexpr V3 north{-1670,-1260,164}, south{-1600,400,128};
    // Swing over both Highbank ramps before turning back between Crest and Bourse.
    auto path = fillets({north.xy(),{north.x,-1110},{-1795,-780},{-1585,-455},
                         {south.x,190},south.xy()},410,north.z);
    liftPath(path,[length=float(horizontalLength(path))](float s) {
        return -59*gradeFraction(s-40,1120,120) + 23*gradeFraction(s-1160,length-1200,115);
    });
    path.back() = south;
    addRoad(city,"Crown Lift",Street::Avenue,Deck::Viaduct,std::move(path)).limit = 90/3.6f;
}

static void relayRise(City& city) {
    constexpr V3 north{1400,-1345,158}, south{1560,504,120};
    // Sweep over Transbay and Kiln, then dip above Gauge just west of the Foundry skywalk.
    auto path = fillets({north.xy(),{1400,-1110},{1960,-780},{1240,20},
                         {1560,320},south.xy()},305,north.z);
    liftPath(path,[=,length=float(horizontalLength(path))](float s) {
        constexpr float low = 86, bottom = 1360, level = 40;
        return (low-north.z)*gradeFraction(s-level,bottom-level,110)
             + (south.z-low)*gradeFraction(s-bottom,length-bottom-level,110);
    });
    path.back() = south;
    addRoad(city,"Relay Rise",Street::Avenue,Deck::Viaduct,std::move(path)).limit = 100/3.6f;
}

static void lockerIncline(City& city) {
    // Mint already takes the north arm of Crown Terrace. Branch from its level straight.
    constexpr V3 mint{-1946,-490,44}, locker{-1670,-1260,164};
    splitStreet(city,mint,true);
    city.roads.back().limit = 70/3.6f;

    // Duck under the West Lantern ramps, then climb past Venn's lower and upper bends.
    auto path = fillets({mint.xy(),{-3080,mint.y},{-3195,-1764},{-2740,-2320},
                         {-2300,-1960},{-2240,locker.y},locker.xy()},375,mint.z);
    liftPath(path,[=,length=float(horizontalLength(path))](float s) {
        return 58*gradeFraction(s-430,1460,260)
             + 62*gradeFraction(s-2080,length-2250,240);
    });
    path.back() = locker;
    addRoad(city,"Locker Incline",Street::Avenue,Deck::Viaduct,std::move(path)).limit = 100/3.6f;
}

static void repeaterRise(City& city) {
    constexpr V3 gantry{1800,-1704,44}, summit{1400,-1345,158};
    greenWave(city.nodes[roadNode(city,gantry)],0);
    constexpr float split = 2605;
    auto path = fillets({gantry.xy(),{1800,-1860},{2030,-2220},{2720,-2510},
                         {2120,-470},{3000,-610},{3000,summit.y},{split+30,summit.y}},307,gantry.z);

    // Split between piers so both passes are selectable on the map.
    // Sample the change in pavement crown at 2 m intervals on each side.
    auto tangent = [&](float end) {
        for (int i=30; i>=0; i-=2) straightTo(path,{end+i,summit.y,gantry.z});
    };
    tangent(split);
    const auto count = path.size();
    tangent(split-30);
    tangent(summit.x);
    liftPath(path,[length=float(horizontalLength(path))](float s) {
        // Gain the first 18 m early to clear Signal Hill Road.
        return 18*gradeFraction(s-36,600,100) + 96*gradeFraction(s-36,length-76,160);
    });
    path.back() = summit;
    auto span = [&](std::vector<V3> line) {
        addRoad(city,"Repeater Rise",Street::Avenue,Deck::Viaduct,std::move(line)).limit = 100/3.6f;
    };
    auto cut = path.begin()+count-1;
    span({path.begin(),cut+1});
    span({cut,path.end()});
}

// The old paper fares came up from the ferry slips along this road.
static void nightClerk(City& city) {
    constexpr V3 market{-1425,678,52}, west{-1600,400,128};
    greenWave(city.nodes[roadNode(city,market)],0);
    auto path = fillets({market.xy(),{market.x,950},{-2180,1160},{-2180,1485}},250,market.z);
    auto quay = fillets({path.back().xy(),{-2180,1810},{-2750,2260},{-3230,1400},
                         {-2960,west.y},west.xy()},435,market.z);
    path.insert(path.end(),quay.begin()+1,quay.end());

    // Dip under West Lantern near the market, then cross above it on the return.
    liftPath(path,[=,length=float(horizontalLength(path))](float s) {
        return -16*gradeFraction(s-38,432,98) + 119*gradeFraction(s-625,2540,205)
             - 27*gradeFraction(s-3440,length-3480,180);
    });
    path.back() = west;
    addRoad(city,"Night Clerk Road",Street::Avenue,Deck::Viaduct,std::move(path)).limit = 90/3.6f;
}

// Rise over the empties yard, then turn back toward the harbor above Rivet.
static void glazeLift(City& city) {
    constexpr V3 claybank{1570,846,41}, landing{1560,504,120};
    greenWave(city.nodes[roadNode(city,claybank)],0);
    auto path = fillets({claybank.xy(),{1570,550},{1900,550}},245,claybank.z);
    auto sweep = fillets({path.back().xy(),{2110,550},{2630,1260},{3195,1260},
                          {3195,180},{2650,180},{2020,504},landing.xy()},360,claybank.z);
    path.insert(path.end(),sweep.begin()+1,sweep.end());
    liftPath(path,[=,length=float(horizontalLength(path))](float s) {
        constexpr float crest = 135, summit = 2730;
        return (crest-claybank.z)*gradeFraction(s-40,summit-40,235)
             - (crest-landing.z)*gradeFraction(s-summit,length-summit-40,240);
    });
    path.back() = landing;
    addRoad(city,"Glaze Lift",Street::Avenue,Deck::Viaduct,std::move(path)).limit = 95/3.6f;
}

static void mintInterchange(City& city) {
    constexpr V3 fork{-1520,-818,23}, exit{-1900,-838,6}, entry{-1900,-798,6};
    splitStreet(city,fork);
    greenWave(splitStreet(city,exit,true),0);
    greenWave(splitStreet(city,entry,true),0);

    // Keep the fork level until the decks separate, then clear Crest Road
    // before flattening out for the last 30 metres at the lights.
    for (bool entering : {false,true}) {
        V3 landing = entering ? entry : exit;
        auto path = rampFork(fork,{-1,0},fork.y-landing.y,36);
        straightTo(path,{landing.xy(),fork.z});
        float length = float(horizontalLength(path));
        liftPath(path,[=](float s) {
            return (landing.z-fork.z)*gradeFraction(s-90,length-120,42);
        });
        path.back() = landing;
        if (entering) std::reverse(path.begin(),path.end());
        addRoad(city,entering ? "Transbay Entry" : "Mint Street Exit",
                Street::Ramp,Deck::Viaduct,std::move(path));
    }
}

static void stationInterchange(City& city) {
    // Keep the original Station Road start and both race finishes together.
    splitStreet(city,{550,-1450,16},true);
    greenWave(splitStreet(city,{900,-1375,6},true),0);
    greenWave(splitStreet(city,{900,-1525,6},true),0);
    auto elevation = [](float s) { return 16-10*smooth(75,350,s); };
    diamondRamp(city,"Station Road Exit",{900,-1450},{1,0},true,elevation);
    diamondRamp(city,"Sable Entry",{900,-1450},{-1,0},false,elevation);
}

void buildRoads(City& city) {
    city.roads.clear();
    city.nodes.clear();
    cityStreets(city);
    ferryTerminal(city);
    breakwater(city);
    mountainPass(city);
    bayCrossing(city);
    bypass(city);
    diamond(city,"Q",{-1500,1350},{1,0});
    diamond(city,"I",{0,1350},{1,0});
    diamond(city,"K",{1500,1350},{1,0});
    diamond(city,"W",{-2600,-420},{0,1});
    diamond(city,"E",{2600,-420},{0,1});
    innerHarbor(city);
    serviceRoads(city);
    foundryDiamond(city);
    transbayExpressway(city);
    kilnExpressway(city);
    eastLifts(city);
    westLantern(city);
    upperCrossings(city);
    crownTerrace(city);
    lanternTerrace(city);
    foundryViaduct(city);
    helixViaduct(city);
    outerBight(city);
    sterlingExchange(city);
    highbankExchange(city);
    beaconLine(city);
    saltglassWay(city);
    crownLift(city);
    relayRise(city);
    lockerIncline(city);
    repeaterRise(city);
    nightClerk(city);
    glazeLift(city);
    skyportRoads(city);
    speedwayRoads(city);
    mintInterchange(city);
    stationInterchange(city);
}

} // namespace night

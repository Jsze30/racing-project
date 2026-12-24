#include "NSGame.h"

namespace night {

namespace {
constexpr RGB Ink = 0x091218, Paper = 0xf7f5ec, Silver = 0xcbd9dc;
constexpr RGB Amber = 0xffc477, SeaGlass = 0x86e4d0;
constexpr RGB Cyan = 0x69eff0;
}

void Canvas::text(V2 p, std::string_view s, float textHeight, RGB color, Align anchor, float alpha) {
    if (s.empty() || textHeight <= 0 || alpha <= 0) return;
    items.push_back({Glyph::Text, p, {}, {}, color, sat(alpha), textHeight, std::string(s), anchor});
}

void Canvas::line(V2 a, V2 b, float thickness, RGB color, float alpha) {
    if (thickness <= 0 || alpha <= 0 || len2(b-a) == 0) return;
    items.push_back({Glyph::Line, a, b, {}, color, sat(alpha), thickness, {}});
}

void Canvas::rect(V2 topLeft, V2 extent, RGB color, float alpha, float radius) {
    if (extent.x <= 0 || extent.y <= 0 || alpha <= 0) return;
    items.push_back({Glyph::Rect, topLeft, extent, {}, color, sat(alpha), radius, {}});
}

void Canvas::glass(V2 topLeft, V2 extent, float radius, float alpha) {
    if (extent.x <= 0 || extent.y <= 0 || alpha <= 0) return;
    items.push_back({Glyph::Glass, topLeft, extent, {}, Ink, sat(alpha), radius, {}});
}

void Canvas::tri(V2 a, V2 b, V2 c, RGB color, float alpha) {
    if (alpha <= 0) return;
    items.push_back({Glyph::Triangle, a, b, c, color, sat(alpha), 1, {}});
}

namespace {

void quad(Canvas& canvas, V2 a, V2 b, V2 c, V2 d, RGB color, float alpha = 1) {
    canvas.tri(a,b,c,color,alpha);
    canvas.tri(a,c,d,color,alpha);
}

std::string whole(float value) {
    return std::to_string(static_cast<int>(std::round(value)));
}

std::string timeLabel(const Game& game) {
    const int minute = game.minuteOfDay();
    auto twoDigits = [](int n) { return (n < 10 ? "0" : "") + std::to_string(n); };
    return twoDigits(minute / 60) + ":" + twoDigits(minute % 60);
}

std::string distanceLabel(float meters) {
    if (meters < .2f * MetersPerMile) return whole(std::max(0.f, meters) / MetersPerFoot) + " ft";
    const int tenths = static_cast<int>(std::round(meters * 10 / MetersPerMile));
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " mi";
}

// Canvas has no font measurement API. Budget advances by glyph class and leave
// room for the difference between the packaged face and the host fallback.
float textWidth(std::string_view text, float size) {
    float width = 0;
    for (char ch : text) {
        if (std::string_view(" iIlj.,:'!|").find(ch) != std::string_view::npos) width += .32f;
        else if (std::string_view("WwMm@").find(ch) != std::string_view::npos) width += .91f;
        else width += ch >= 'A' && ch <= 'Z' ? .72f : .60f;
    }
    return width * size;
}

void paragraph(Canvas& c, V2 at, std::string_view text, float width, float size) {
    while (!text.empty()) {
        auto end = text.size();
        while (textWidth(text.substr(0, end), size) > width) {
            const auto space = text.rfind(' ', end-1);
            if (space == std::string_view::npos) break;
            end = space;
        }
        c.text(at, text.substr(0, end), size, Silver);
        at.y += size * 1.32f;
        text.remove_prefix(std::min(end+1, text.size()));
    }
}

void outline(Canvas& c, V2 p, V2 size, RGB color, float weight = 1) {
    c.rect(p, {size.x, weight}, color);
    c.rect(p + V2{0, size.y-weight}, {size.x, weight}, color);
    c.rect(p, {weight, size.y}, color);
    c.rect(p + V2{size.x-weight, 0}, {weight, size.y}, color);
}

// A map's east vector encodes both its rotation and its scale in screen units.
struct Chart {
    V2 origin, size, center, east;

    V2 project(V2 p) const {
        V2 delta = p-center;
        return origin + size*.5f + east*delta.x + right(east)*delta.y;
    }

    bool contains(V2 p, float inset) const {
        p -= origin;
        return p.x >= inset && p.y >= inset && p.x <= size.x-inset && p.y <= size.y-inset;
    }

    // The rectangular chart sits inside the rounded glass rim.
    void fill(Canvas& c, std::array<V2,4> corners, RGB color) const {
        // Each half-plane adds at most one vertex to a convex polygon.
        std::array<V2,8> points, next;
        std::copy(corners.begin(),corners.end(),points.begin());
        int count = 4;
        auto clip = [&](auto distance) {
            if (count < 3) return;
            V2 a = points[count-1];
            float da = distance(a);
            int n = 0;
            for (int i=0; i<count; ++i) {
                const V2 b = points[i];
                const float db = distance(b);
                if ((da < 0) != (db < 0)) next[n++] = lerp(a,b,da/(da-db));
                if (db >= 0) next[n++] = b;
                a = b;
                da = db;
            }
            count = n;
            std::copy_n(next.begin(),count,points.begin());
        };
        const V2 end = origin+size;
        clip([&](V2 p){ return p.x-origin.x; });
        clip([&](V2 p){ return end.x-p.x; });
        clip([&](V2 p){ return p.y-origin.y; });
        clip([&](V2 p){ return end.y-p.y; });
        for (int i=2; i<count; ++i)
            c.tri(points[0],points[i-1],points[i],color);
    }

    // Clip both ends, including through roads with both endpoints off the map.
    void segment(Canvas& c, V2 a, V2 b, float weight, RGB color) const {
        const V2 d = b-a;
        float lo = 0, hi = 1;
        auto clip = [&](float start, float step, float extent) {
            float margin = weight*.5f;
            if (std::abs(step) < 1e-6f) return start >= margin && start <= extent-margin;
            float t0 = (margin-start)/step, t1 = (extent-margin-start)/step;
            lo = std::max(lo, std::min(t0,t1));
            hi = std::min(hi, std::max(t0,t1));
            return lo < hi;
        };
        const V2 start = a-origin;
        if (clip(start.x,d.x,size.x) && clip(start.y,d.y,size.y))
            c.line(a+d*lo, a+d*hi, weight, color);
    }

    // Keep junctions and reduce each centerline to subpixel chord error.
    void path(Canvas& c, std::span<const V3> points, float weight, RGB color) const {
        if (points.size() < 2) return;
        const V2 a = points.front().xy(), b = points.back().xy(), d = b-a;
        const float inv = len2(d) > 0 ? 1/len2(d) : 0;
        float worst = .36f / len2(east);
        std::size_t split = 0;
        for (std::size_t i = 1; i+1 < points.size(); ++i) {
            const V2 offset = points[i].xy()-a;
            const float error = len2(offset - d*sat(dot(offset,d)*inv));
            if (error > worst) {
                worst = error;
                split = i;
            }
        }
        if (split == 0) {
            segment(c, project(a), project(b), weight, color);
            return;
        }
        path(c, points.first(split+1), weight, color);
        path(c, points.subspan(split), weight, color);
    }
};

void harbor(Canvas& c, const Chart& map) {
    // Cache the world's wet intervals as strips. Both charts can rotate and
    // clip them, without maintaining a second set of coastline coordinates.
    static const auto water = [] {
        std::vector<std::array<V2,4>> strips;
        std::vector<std::pair<V2,V2>> seawalls;
        std::vector<float> previous, row, ends;
        constexpr float step = 10;
        float start = -2700;
        for (float y=-2700; y<=2700; y+=step) {
            row.clear();
            bool wet = false;
            for (float x=-3200; x<=3200; x+=32) {
                if (waterAt({x,y}) == wet) continue;
                float lo = x-32, hi = x;
                while (hi-lo > 1) {
                    const float mid = (lo+hi)*.5f;
                    if (waterAt({mid,y}) == wet) lo = mid;
                    else hi = mid;
                }
                row.push_back((lo+hi)*.5f);
                wet = !wet;
            }
            if (previous == row && y < 2700) continue;
            // At a step in the quay, only the differences between wet
            // intervals are exposed. Pair the combined, sorted endpoints.
            auto continuous = [y](float a, float b) {
                const float x = (a+b)*.5f;
                return std::abs(a-b)<32 || waterAt({x,y-1}) != waterAt({x,y-step+1});
            };
            const bool join = std::equal(previous.begin(),previous.end(),row.begin(),row.end(),continuous);
            if (!join) {
                ends.resize(previous.size()+row.size());
                std::merge(previous.begin(),previous.end(),row.begin(),row.end(),ends.begin());
                for (std::size_t i=1; i<ends.size(); i+=2)
                    if (ends[i]-ends[i-1] > 1) seawalls.emplace_back(V2{ends[i-1],y},V2{ends[i],y});
            }
            for (std::size_t i=1; i<previous.size(); i+=2) {
                const float l = previous[i-1], r = previous[i];
                if (start < y-step)
                    strips.push_back({V2{l,start}, V2{r,start}, V2{r,y-step}, V2{l,y-step}});
                strips.push_back({V2{l,y-step}, V2{r,y-step},
                                  V2{join ? row[i] : r,y}, V2{join ? row[i-1] : l,y}});
            }
            previous.swap(row);
            start = y;
        }
        return std::pair{std::move(strips),std::move(seawalls)};
    }();
    const float radius = .5f*len(map.size)/len(map.east);
    for (const auto& strip : water.first) {
        if (strip[2].y < map.center.y-radius || strip[0].y > map.center.y+radius ||
            std::min(strip[0].x,strip[3].x) > map.center.x+radius ||
            std::max(strip[1].x,strip[2].x) < map.center.x-radius) continue;
        const V2 a = map.project(strip[0]), b = map.project(strip[1]);
        const V2 d = map.project(strip[2]), e = map.project(strip[3]);
        map.fill(c,{a,b,d,e},0x063544);
        map.segment(c,a,e,1,0x367485);
        map.segment(c,b,d,1,0x367485);
    }
    for (const auto& [a,b] : water.second)
        map.segment(c,map.project(a),map.project(b),1,0x367485);
}

void blocks(Canvas& c, const Chart& map, const City& city, bool local = true) {
    const float scale = len(map.east);
    const float reach = .5f*len(map.size)/scale + CellSize;
    for (int y=cellCoord(map.center.y-reach); y<=cellCoord(map.center.y+reach); ++y) {
        for (int x=cellCoord(map.center.x-reach); x<=cellCoord(map.center.x+reach); ++x) {
            const auto cell = city.cells.find(cellKey(x,y));
            if (cell == city.cells.end()) continue;
            for (int i : cell->second.lots) {
                const Lot& lot = city.lots[i];
                const V2 p = map.project(lot.base.xy());
                const float radius = .5f*len(lot.size)*scale;
                if (!map.contains(p,-radius)) continue;
                const V2 axis = rotate(map.east,lot.yaw);
                const V2 a = axis*(.5f*lot.size.x), b = right(axis)*(.5f*lot.size.y);
                const RGB color = lot.landmark != Landmark::None ? 0x518b91 :
                                  lot.height > 65 ? 0x304857 : 0x223440;
                if (!map.contains(p,radius)) map.fill(c,{p-a-b,p+a-b,p+a+b,p-a+b},color);
                else if (!local && std::min(std::abs(a.x),std::abs(a.y)) < .01f) {
                    // One pixel-snapped command per aligned parcel on the north-up atlas.
                    const V2 half{std::abs(a.x)+std::abs(b.x),std::abs(a.y)+std::abs(b.y)};
                    c.rect(p-half,half*2,color);
                } else quad(c,p-a-b,p+a-b,p+a+b,p-a+b,color);
            }
        }
    }
}

void streets(Canvas& c, const Chart& map, const City& city, bool local) {
    const float radius = .5f * len(map.size)/len(map.east);
    std::vector<const Road*> express, ramps;
    for (const Road& road : city.roads) {
        if (road.path.empty()) continue;
        // By arc length, even the farthest bend must lie within this reach.
        const float reach = radius + .5f * road.length();
        if (local && !road.arc.empty() &&
            len2(road.at(road.length()*.5f).xy()-map.center) > reach*reach) continue;
        if (road.kind == Street::Express && road.deck != Deck::Tunnel) {
            express.push_back(&road);
            continue;
        }
        if (road.kind == Street::Ramp) {
            ramps.push_back(&road);
            continue;
        }
        const bool avenue = road.kind == Street::Avenue || road.kind == Street::Express;
        const bool minor = road.kind == Street::Local;
        const float weight = local ? (avenue ? 4.4f : minor ? 2.3f : 3.1f) : (minor ? 1.15f : 1.8f);
        const RGB color = road.deck == Deck::Tunnel ? 0x516679 :
                          avenue ? 0x9fb4be : minor ? 0x627986 : 0x86a1b2;
        map.path(c, road.path, weight, color);
    }
    // Ink beneath the elevated deck separates flyovers from surface junctions.
    for (const Road* road : express) map.path(c,road->path,local ? 9 : 5,Ink);
    for (const Road* road : ramps) map.path(c,road->path,local ? 3.1f : 1.8f,0x86a1b2);
    for (const Road* road : express) map.path(c,road->path,local ? 6 : 2.8f,0xb0d6db);
    if (local) for (const Road* road : express) map.path(c,road->path,1.4f,0x467481);
}

void playerMark(Canvas& c, V2 at, V2 forward, float scale = 1) {
    for (float radius : {12.f, 8.f}) {
        const V2 f = forward*(radius*scale), r = right(f)*.88f;
        const V2 tip = at+f*1.4f, tail = at-f*.9f;
        const V2 notch = at-f*.46f;
        c.tri(tip,tail+r,notch,radius > 8 ? Ink : Paper);
        c.tri(tip,notch,tail-r,radius > 8 ? Ink : Cyan);
    }
}

void marker(Canvas& c, V2 p, bool focused) {
    const float side = focused ? 13 : 8;
    const V2 size{side,side}, corner = p-size*.5f;
    c.rect(corner-V2{2,2}, size+V2{4,4}, Ink);
    if (focused) outline(c, corner, size, Amber, 3);
    else c.rect(corner, size, Silver);
}

const Destination* stopFor(int index) {
    const auto i = static_cast<std::size_t>(index);
    return i < destinations().size() ? &destinations()[i] : nullptr;
}

void remainingRoute(Canvas& c, const Chart& map, const Navigation& nav) {
    // Walk back from the goal so loops cannot snap to the wrong branch.
    const std::span<const V3> line = nav.route.line;
    if (line.size() < 2) return;
    float remaining = nav.remaining;
    std::size_t first = line.size()-1;
    while (first > 0 && remaining > 0) {
        const V3 end = line[first], start = line[first-1];
        const float length = len(end-start);
        if (remaining < length) {
            const V2 here = lerp(end.xy(), start.xy(), remaining/length);
            map.segment(c, map.project(here), map.project(end.xy()), 4, Amber);
            break;
        }
        remaining -= length;
        --first;
    }
    map.path(c, line.subspan(first), 4, Amber);
}

constexpr V2 MiniMapSize{246,154}, GaugeSize{198,90};

void miniMap(Canvas& c, const Game& game, V2 bottomLeft) {
    const Vehicle& v = game.player;
    const V2 origin = bottomLeft-V2{0,MiniMapSize.y};
    c.glass(origin,MiniMapSize,18,.64f);
    const V2 size = MiniMapSize-V2{18,40};
    const float scale = lerp(.175f,.135f,smooth(40,145,v.kmh()));
    const float ahead = v.gear < 0 ? -16 : 24;
    Chart map{origin+V2{9,9}, size, v.p.xy()+dir(v.yaw)*(ahead/scale),
              dir(-v.yaw-Pi*.5f)*scale};
    harbor(c, map);
    blocks(c, map, *game.city);
    streets(c, map, *game.city, true);

    const V2 car = map.project(v.p.xy());
    const Navigation& nav = game.nav;
    if (const auto* destination = stopFor(nav.destination)) {
        remainingRoute(c, map, nav);
        const V2 stop = map.project(destination->p.xy());
        if (map.contains(stop, 10)) marker(c, stop, true);
    } else {
        for (const Destination& district : destinations()) {
            const V2 stop = map.project(district.p.xy());
            if (map.contains(stop,7) && len2(stop-car) > 22*22) marker(c,stop,false);
        }
    }
    playerMark(c, car, {0,-1});

    constexpr std::string_view bearings[]{"E","SE","S","SW","W","NW","N","NE"};
    const int headingIndex = int(std::lround(wrapAngle(v.yaw)*8/Tau)) + 8;
    std::string_view address = zoneName(zoneAt(v.p.xy()));
    // At crossings a side street can support the tires for a few frames.
    // Keep the displayed street aligned with the route through the junction.
    const auto& city = *game.city;
    const Hit here = routeMatch(city, v.p, v.travelHeading(), city.sample(v.p,v.road));
    if (here.valid()) {
        const Road& road = city.roads[here.road];
        if (road.kind != Street::Ramp && !road.name.empty()) address = road.name;
    }
    const V2 label = bottomLeft-V2{0,25};
    c.line(label+V2{38,2},label+V2{32,14},1.5f,Silver,.5f);
    c.text(label+V2{20,0},bearings[headingIndex%8],15,Cyan,Align::Center);
    c.text(label+V2{45,0},address,std::min(16.f,135/textWidth(address,1)),Paper);
    c.text(label+V2{MiniMapSize.x-14,0},timeLabel(game),16,Silver,Align::Right);
}

void speedDigit(Canvas& c, V2 at, int digit) {
    // Clockwise from the top bar, with the waist last. Shared slanted cuts
    // keep the three digit positions fixed while the speed changes.
    constexpr unsigned masks[]{0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
    auto point = [&](float x, float y) { return at+V2{x+(42-y)*.16f,y}; };
    auto bar = [&](int bit, V2 a, V2 b, V2 d, V2 e) {
        const bool litBar = digit >= 0 && (masks[digit] & (1u << bit));
        quad(c,a,b,d,e,litBar ? Paper : 0x20323b);
    };
    bar(0,point(1,0),point(23,0),point(18,5),point(6,5));
    bar(1,point(24,1),point(24,20),point(19,17),point(19,6));
    bar(2,point(24,22),point(24,41),point(19,36),point(19,25));
    bar(3,point(23,42),point(1,42),point(6,37),point(18,37));
    bar(4,point(0,41),point(0,22),point(5,25),point(5,36));
    bar(5,point(0,20),point(0,1),point(5,6),point(5,17));
    const RGB waist = digit >= 0 && (masks[digit]&64) ? Paper : 0x20323b;
    quad(c,point(1,21),point(6,18.5f),point(18,18.5f),point(23,21),waist);
    quad(c,point(23,21),point(18,23.5f),point(6,23.5f),point(1,21),waist);
}

void revCounter(Canvas& c, V2 origin, float revs, float limit) {
    // Each lens follows the same tangent, 60 degree bend and straight.
    constexpr float radius = 40, bend = radius*Pi/3;
    auto edge = [&](float s, float inset) {
        const float arc = clamp(s,-bend,0.f);
        const V2 tangent = dir(arc/radius);
        return origin+V2{70,radius} + tangent*(s-arc) - right(tangent)*(radius-inset);
    };
    constexpr int count = 25;
    constexpr float pitch = 200.f/count;
    const int active = int(std::round(revs*count));
    for (int i=0; i<count; ++i) {
        const float start = -95+i*pitch, end = start+pitch-1.8f;
        const bool hot = float(i)/count >= limit;
        const bool warning = float(i)/count >= limit-.12f;
        const RGB off = hot ? 0xb45441 : warning ? 0x896544 : 0x39535f;
        const RGB on = hot ? 0xff654d : warning ? Amber : Cyan;
        const float depth = (i+1)%5 == 0 ? 15 : 12;
        quad(c,edge(start,4),edge(end,4),edge(end-2,depth),edge(start-2,depth),
             i<active ? on : off);
    }
}

void speedometer(Canvas& c, const Vehicle& v, V2 bottomRight) {
    const Spec& model = spec(v.model);
    const V2 origin = bottomRight-GaugeSize;
    c.glass(origin,GaugeSize,18,.64f);
    const V2 p = origin+V2{8,6};
    const bool upshift = v.gear > 0 && !model.electric && std::size_t(v.gear)<model.ratios.size()
                         && model.ratios[v.gear]>0;
    // NSDynamics shifts at 96% of redline. Single speeds and top gear run to the limiter.
    const float limit = upshift ? .96f : 1.f;
    const float revs = sat(v.rpm/model.redline);
    revCounter(c,p,revs,limit);
    int speed = std::clamp(int(std::round(v.mph())),0,999);
    for (int i=0; i<3; ++i) {
        speedDigit(c,p+V2{101.f-29*i,25},i && !speed ? -1 : speed%10);
        speed /= 10;
    }
    const std::string gear = v.gear < 0 ? "R" : model.ratios[1] == 0 ? "D" : std::to_string(v.gear);
    const bool shift = upshift && revs >= limit-.06f;
    quad(c,p+V2{139,23},p+V2{172,23},p+V2{167,50},p+V2{134,50},shift ? 0xff654d : Amber);
    c.text(p+V2{153,20},gear,31,Ink,Align::Center);
    c.text(p+V2{151,52},"mph",18,Paper,Align::Center);
}

void guidance(Canvas& c, const Navigation& nav, V2 at) {
    const Destination* destination = stopFor(nav.destination);
    if (!destination || nav.route.line.empty()) return;
    const auto district = destination->name;
    const float angle = std::abs(nav.turnAngle);
    const bool left = nav.turnAngle < 0;
    const bool straight = angle < radians(12), back = angle > radians(155);
    const bool bear = angle < radians(50);
    const std::string_view turn = straight ? "Ahead" : back ? "U-turn" :
                                  bear ? (left ? "Bear left" : "Bear right") :
                                  left ? "Left" : "Right";
    const auto turnDistance = nav.turnDistance < 3 ? "Now" : distanceLabel(nav.turnDistance);
    std::string target(district);
    if (nav.remaining > nav.turnDistance+1) target += "   " + distanceLabel(nav.remaining);
    std::string_view street = nav.nextStreet;
    if (street == district) street = {};
    const float width = std::max({222.f, textWidth(street,18)+28, textWidth(target,15)+28,
                                  textWidth(turn,24)+textWidth(turnDistance,24)+80});
    c.glass(at, {width, street.empty() ? 71.f : 95.f}, 18);

    // Phosphor Bold arrows on the original 256-unit grid. Keep U-turns on
    // the median side, including when turnAngle is positive pi.
    const auto point = [&](V2 p) {
        if (left && !back) p.x = 256 - p.x;
        return at + V2{10,7} + p*.125f;
    };
    const auto stroke = [&](V2 a, V2 b) { c.line(point(a),point(b),3,Amber); };
    const auto arc = [&](V2 center, float radius, float start, float sweep) {
        V2 previous = center + dir(start)*radius;
        for (int i=1; i<=8; ++i) {
            const V2 next = center + dir(start+sweep*i/8)*radius;
            stroke(previous,next);
            previous = next;
        }
    };
    if (straight) {
        stroke({128,216},{128,40});
        stroke({56,112},{128,40});
        stroke({128,40},{200,112});
    } else if (back) {
        stroke({200,176},{200,88});
        arc({144,88},56,0,-Pi);
        stroke({88,88},{88,216});
        stroke({40,168},{88,216});
        stroke({88,216},{136,168});
    } else if (bear) {
        stroke({64,192},{192,64});
        stroke({88,64},{192,64});
        stroke({192,64},{192,168});
    } else {
        arc({128,200},96,Pi,Pi*.5f);
        stroke({128,104},{224,104});
        stroke({176,56},{224,104});
        stroke({224,104},{176,152});
    }
    c.text(at+V2{50,9}, turn, 24, Amber);
    c.text(at+V2{width-14,9}, turnDistance, 24, Paper, Align::Right);
    if (!street.empty()) c.text(at+V2{14,39}, street, 18, Paper);
    c.text(at+V2{14,street.empty() ? 42.f : 66.f}, target, 15, Silver);
}

void drive(Canvas& c, const Game& game) {
    const V2 inset{c.width*.05f,c.height*.05f};
    const bool instruments = game.screen == Screen::Drive && game.hud;
    const Spawn& garage = game.city->garage;
    const bool inBay = game.player.road == garage.road;
    const bool inbound = inBay && std::abs(game.player.speed()) < .6f &&
                         dot(dir(game.player.yaw),dir(garage.yaw)) < -.4f;
    if (instruments) {
        miniMap(c, game, {inset.x,c.height-inset.y});
        speedometer(c, game.player, {c.width-inset.x,c.height-inset.y});
        if (game.wrongWayTime >= .75f || inbound) {
            const auto title = inbound ? (game.gamepad ? "D-pad up  Garage" : "G  Garage") : "Wrong way";
            const auto prompt = game.gamepad ? "Hold D-pad left to reset" : "Hold Backspace to reset";
            c.glass(inset,{std::max(222.f,textWidth(prompt,18)+28),71},18);
            c.text(inset+V2{14,9},title,24,inbound ? Amber : 0xff8064);
            c.text(inset+V2{14,39},prompt,18,Paper);
        } else {
            guidance(c, game.nav, inset);
        }
    }
    const bool holding = game.resetTime > 0 && !game.needResetRelease;
    const float fromBay = len(game.player.p - garage.p);
    const bool firstDrive = instruments && inBay && !inbound && fromBay < 5 && game.noticeTime <= 0;
    if (!holding && !firstDrive && (game.noticeTime <= 0 || game.notice.empty())) return;
    std::string_view controls = game.player.gear < 0
        ? (game.gamepad ? "Stop, hold LT and tap X to drive forward" : "Stop, hold S and tap R to drive forward")
        : (game.gamepad ? "RT  Drive    LT  Brake    Left stick  Steer    D-pad up  Garage    Menu  Help"
                        : "W  Drive    S  Brake    A / D  Steer    G  Garage    M  Atlas    Esc  Help");
    // Keep the launch hint between the map and speedometer, clear of the car.
    const float afterMap = inset.x + MiniMapSize.x + 12;
    const float available = c.width - inset.x - GaugeSize.x - 12 - afterMap;
    if (firstDrive && textWidth(controls,17)+32 > available) {
        if (game.player.gear < 0)
            controls = game.gamepad ? "LT + X  Drive forward" : "S + R  Drive forward";
        else if (available >= 440)
            controls = game.gamepad ? "RT  Drive    LT  Brake    Menu  Help" : "W  Drive    S  Brake    A / D  Steer    Esc  Help";
        else
            controls = game.gamepad ? "RT / LT    Menu  Help" : "WASD    Esc  Help";
    }
    const std::string_view message = holding ? "Reset vehicle" : firstDrive ? controls : std::string_view(game.notice);
    const float alpha = holding ? 1.f : firstDrive ? smooth(5,2,fromBay) :
        smooth(0,.25f,game.noticeTime);
    const float maxWidth = firstDrive ? available : c.width*.9f;
    const float size = std::min(17.f,(maxWidth-32)/textWidth(message,1));
    const float width = std::max(168.f, textWidth(message,size)+32);
    const bool aboveMap = instruments && !firstDrive && width > available;
    float x = (c.width-width)*.5f;
    if (instruments && !aboveMap) x = std::max(x, afterMap);
    const V2 p{x, c.height-inset.y-48-(aboveMap ? MiniMapSize.y+12 : 0)};
    c.glass(p, {width,48}, 16, .57f*alpha);
    c.text(p+V2{width*.5f,24-size*.59f}, message, size, Paper, Align::Center, alpha);
    if (holding) c.rect(p+V2{16,39}, {(width-32)*sat(game.resetTime),3}, Amber, 1, 1);
}

void menuRow(Canvas& c, V2 p, V2 size, std::string_view label, bool focus,
             std::string_view value = {}, bool active = false) {
    if (focus) {
        c.rect(p, size, 0xb2f1f9, .54f, 10);
        c.rect(p+V2{1,1}, size-V2{2,2}, 0x0f2c35, .81f, 9);
    }
    const float height = size.y < 40 ? 17 : 20;
    const float y = p.y + (size.y-height)*.5f-1;
    c.text({p.x+13,y}, label, height, active ? SeaGlass : Paper);
    c.text({p.x+size.x-13,y+1}, value, height-2, focus ? Cyan : Silver, Align::Right);
}

void menuFooter(Canvas& c, const Game& game, V2 at, float width, std::string_view action) {
    c.rect(at, {width,1}, Paper, .23f);
    c.text(at+V2{0,14}, (game.gamepad ? "A  " : "Return  ") + std::string(action), 15, Paper);
    c.text(at+V2{width*.57f,14}, game.gamepad ? "D-pad" : "Up / Down", 15, Silver, Align::Center);
    c.text(at+V2{width,14}, game.gamepad ? "B  Back" : "Esc  Back", 15, Silver, Align::Right);
}

void garage(Canvas& c, const Game& game) {
    const int selected = std::clamp(game.selection, 0, ModelCount-1);
    // Keep the center of the preview clear, including on a tall display.
    const V2 origin{c.width*.05f, c.height >= c.width ? c.height*.05f : (c.height-548)*.5f};
    c.glass(origin, {298,548}, 22);
    const V2 p = origin + V2{22,21};
    c.text(p, "Garage", 33, Paper);
    for (int i = 0; i < ModelCount; ++i) {
        const auto model = static_cast<Model>(i);
        menuRow(c, p+V2{0,59.f+float(i)*45}, {254,43}, spec(model).name, i == selected,
                game.gamepad ? "" : std::to_string(i+1), model == game.player.model);
    }
    const Spec& car = spec(static_cast<Model>(selected));
    paragraph(c, p+V2{0,345}, car.description, 254, 16);
    constexpr float KilogramsPerPound = .45359237f;
    c.text(p+V2{0,398}, whole(car.mass / KilogramsPerPound)+" lb", 17, Paper);
    c.text(p+V2{254,398}, whole(car.redline)+" rpm", 17, Silver, Align::Right);

    c.text(p+V2{0,433}, "Paint", 17, Paper);
    c.text(p+V2{254,434}, game.gamepad ? "D-pad left/right" : "Left / Right", 15, Silver, Align::Right);
    for (int i = 0; i < FinishCount; ++i) {
        const V2 at = p+V2{40.f+18*i,431};
        if (i == game.previewFinish) c.rect(at, {18,22}, Amber, 1, 5);
        c.rect(at+V2{1.5f,1.5f}, {15,19}, Ink, .8f, 4);
        c.rect(at+V2{3,3}, {12,16}, paintColor(car.model,i), 1, 3);
    }
    menuFooter(c, game, p+V2{0,470}, 254, "Drive");
}

void pauseMenu(Canvas& c, const Game& game) {
    const V2 p{(c.width-622)*.5f,(c.height-454)*.5f};
    c.glass(p-V2{24,22}, {670,498}, 22);
    c.rect(p+V2{311,0}, {1,454}, Paper, .18f);
    c.text(p, "Paused", 34, Paper);
    constexpr std::string_view options[]{"Resume", "Garage", "City atlas", "Graphics", "Instruments", "Time & weather", "Quit"};
    const auto time = timeLabel(game);
    for (int i = 0; i < int(std::size(options)); ++i) {
        std::string_view value;
        if (i == 3) value = game.quality == Quality::Core ? "Core   30 FPS" : "High   60 FPS";
        if (i == 4) value = game.hud ? "On" : "Off";
        if (i == 5) value = time;
        menuRow(c, p+V2{0,62.f+float(i)*48}, {274,46}, options[i], game.selection == i, value);
    }
    menuFooter(c, game, p+V2{0,423}, 274, "Select");
    if (game.noticeTime > 0 && !game.notice.empty()) {
        const float width = std::min(622.f,textWidth(game.notice,18)+36);
        const V2 at = p+V2{311,488};
        c.glass(at-V2{width*.5f,0}, {width,46}, 16);
        c.text(at+V2{0,13}, game.notice, std::min(18.f,(width-36)/textWidth(game.notice,1)), Amber, Align::Center);
    }

    constexpr std::string_view bindings[][3]{
        {"Drive / brake","W / S","RT / LT"}, {"Steer","A / D","Left stick"}, {"Handbrake","Space","A"},
        {"Reverse","Stop, hold S + tap R","Stop, hold LT + tap X"}, {"Camera","C","Y"},
        {"Look around","Mouse","Right stick"}, {"Rear view","Q","RB"},
        {"Photo mode","P, then Return to capture","D-pad down, then A"}, {"Garage","G","D-pad up"},
        {"City atlas","M","D-pad right"}, {"Routes","Tab","Set in city atlas"}, {"Instruments","H","Pause menu"},
        {"Time & weather","T","Pause menu"}, {"Reset","Backspace  1 s","D-pad left  1 s"}
    };
    c.text(p+V2{348,13}, "WHILE DRIVING", 15, Amber);
    float y = p.y+66;
    for (const auto& [action,key,pad] : bindings) {
        c.text({p.x+348,y}, action, 16, Silver);
        c.text({p.x+622,y}, game.gamepad ? pad : key, 16, Paper, Align::Right);
        y += 28;
    }
}

void timeMenu(Canvas& c, const Game& game) {
    const bool weather = game.weatherMenu;
    const bool fixed = weather ? game.weather.fixed : game.timeFixed;
    const V2 size{428,156};
    const V2 origin{c.width*.05f,c.height*.95f-size.y};
    c.glass(origin,size,20);
    const V2 p = origin+V2{20,16};
    const float width = size.x-40;
    c.text(p,weather ? "Weather" : "Time of day",18,Silver);
    c.text(p+V2{width,0},fixed ? "Fixed" : weather ? "Changing" : "Running",
           18,fixed ? Amber : SeaGlass,Align::Right);
    const auto leftRight = game.gamepad ? "D-pad left/right" : "Left / Right";
    if (weather) {
        c.text(p+V2{0,27},game.weather.name(),42,Paper);
        c.text(p+V2{width,41},leftRight,17,Silver,Align::Right);
    } else {
        c.text(p+V2{0,22},timeLabel(game),50,Paper);
        c.text(p+V2{160,25},leftRight,17,Silver);
        c.text(p+V2{160,51},game.gamepad ? "D-pad down/up" : "Down / Up",17,Silver);
        c.text(p+V2{width,25},"1 hour",17,Paper,Align::Right);
        c.text(p+V2{width,51},"5 min",17,Paper,Align::Right);
    }
    c.rect(p+V2{0,88},{width,1},Paper,.23f);
    const auto action = weather ? (fixed ? "Resume changes" : "Freeze weather")
                                : (fixed ? "Resume time" : "Freeze time");
    c.text(p+V2{0,103},std::string(game.gamepad ? "A  " : "Return  ")+action,16,Amber);
    c.text(p+V2{width*.57f,103},std::string(game.gamepad ? "X  " : "Tab  ")+(weather ? "Time" : "Weather"),
           16,Paper,Align::Center);
    c.text(p+V2{width,103},game.gamepad ? "B  Back" : "Esc  Back",16,Silver,Align::Right);
}

// The frozen player and selected district are the only route inputs that
// change in a menu. Keep the preview separate from the active navigation.
const Route& preview(const Game& game) {
    static thread_local std::weak_ptr<const City> owner;
    static thread_local int district = -1;
    static thread_local V3 from;
    static thread_local float yaw = 0;
    static thread_local Route route;
    const Vehicle& v = game.player;
    const float approachYaw = v.speed() > 3 ? heading(v.velocity.xy()) : v.yaw;
    if (district != game.selection || owner.lock() != game.city || len2(from-v.p) > 0 || yaw != approachYaw) {
        owner = game.city;
        district = game.selection;
        from = v.p;
        yaw = approachYaw;
        route = routeTo(*game.city, from, yaw, stopFor(district)->p);
    }
    return route;
}

Chart atlasChart(const Game& game, V2 origin, V2 size, const Route* route) {
    V2 lo = game.player.p.xy(), hi = lo;
    auto include = [&](V2 p) {
        lo = {std::min(lo.x,p.x), std::min(lo.y,p.y)};
        hi = {std::max(hi.x,p.x), std::max(hi.y,p.y)};
    };
    if (game.screen == Screen::Routes && route) {
        for (V3 p : route->line) include(p.xy());
        const V2 target = stopFor(game.selection)->p.xy();
        include(target-V2{1150,900});
        include(target+V2{1150,900});
    } else {
        for (const Road& road : game.city->roads)
            for (V3 p : road.path) include(p.xy());
    }
    const V2 span = hi-lo;
    const float scale = std::min((size.x-72)/std::max(1.f,span.x), (size.y-72)/std::max(1.f,span.y));
    V2 center = (hi+lo)*.5f;
    if (route) {
        // Scroll through spare space along the long axis without cutting off roads.
        const V2 slack = ((size-V2{72,72})/scale-span)*.5f;
        const V2 pan = (stopFor(game.selection)->p.xy()-center)*.35f;
        center += {clamp(pan.x,-slack.x,slack.x),clamp(pan.y,-slack.y,slack.y)};
    }
    return {origin,size,center,{scale,0}};
}

// Check the actual clipped route strokes, including diagonal ramps, and the
// marker rectangles. A line and a box can also separate along the line normal.
bool crossesCaption(const Draw& item, V2 center, V2 half) {
    if (item.kind == Glyph::Rect) {
        const V2 d = item.a + item.b*.5f - center;
        return std::abs(d.x) < half.x+item.b.x*.5f && std::abs(d.y) < half.y+item.b.y*.5f;
    }
    if (item.kind != Glyph::Line) return false;
    const V2 d = (item.b-item.a)*.5f, offset = item.a+d-center;
    half += V2{item.size,item.size};
    const float x = std::abs(d.x), y = std::abs(d.y);
    return std::abs(offset.x) < half.x+x && std::abs(offset.y) < half.y+y &&
           std::abs(cross(offset,d)) < half.x*y+half.y*x;
}

V2 atlasNames(Canvas& c, const Chart& map, const Destination* stop, V2 player,
              std::size_t streetStart, std::size_t overlayStart, V2 focus) {
    const auto overlayEnd = c.items.size();
    std::vector<std::pair<V2,V2>> placed;
    placed.reserve(destinations().size());
    auto clear = [&](V2 center, V2 half) {
        if (!map.contains(center-half,4) || !map.contains(center+half,4)) return false;
        if (std::abs(center.x-player.x) < half.x+13 && std::abs(center.y-player.y) < half.y+13)
            return false;
        for (const auto& [p,r] : placed)
            if (std::abs(center.x-p.x) < half.x+r.x+4 && std::abs(center.y-p.y) < half.y+r.y+4)
                return false;
        for (auto i=overlayStart; i<overlayEnd; ++i)
            if (crossesCaption(c.items[i],center,half+V2{3,3})) return false;
        return true;
    };

    // Prefer a clear view of the elevated deck, even on the compact map.
    auto coversDeck = [&](V2 center, V2 half) {
        for (auto i=streetStart; i<overlayStart; ++i)
            if (c.items[i].color == Ink && crossesCaption(c.items[i],center,half)) return true;
        return false;
    };

    // Reserve the selected caption before laying out the surrounding names.
    auto name = [&](const Destination& district, bool selected) {
        const V2 at = map.project(district.p.xy());
        const float width = textWidth(district.name,16);
        const V2 half = selected ? V2{width*.5f+10,14} : V2{width*.43f+3,10};
        const float x = (half.x+13)*(at.x < map.origin.x+map.size.x*.5f ? -1.f : 1.f);
        const float y = (half.y+14)*(selected && focus.y > at.y ? 1.f : -1.f);
        const V2 options[]{{0,y},{0,-y},{x,0},{-x,0},{x*.7f,y},{-x*.7f,y},
                           {x*.7f,-y},{-x*.7f,-y},{x,y},{-x,y},{x,-y},{-x,-y}};
        V2 center = focus;
        bool found = false;
        for (V2 offset : options) {
            const V2 candidate = at+offset;
            if (!clear(candidate,half)) continue;
            const bool deck = coversDeck(candidate,half);
            if (!found || !deck) center = candidate;
            found = true;
            if (!deck) break;
        }
        if (!found && !selected) return;
        placed.emplace_back(center,half);
        if (selected) {
            focus = center;
            return;
        }
        // A narrow halo keeps the grid visible between letterforms.
        const V2 top = center-V2{0,9};
        for (V2 shift : {V2{-1.5f,0},V2{1.5f,0},V2{0,-1.5f},V2{0,1.5f}})
            c.text(top+shift,district.name,16,Ink,Align::Center);
        c.text(top,district.name,16,Silver,Align::Center);
    };
    if (stop) name(*stop,true);
    for (const Destination& district : destinations())
        if (&district != stop) name(district,false);

    auto waterName = [&](V2 world, std::string_view label) {
        const V2 center = map.project(world);
        if (clear(center,{textWidth(label,15)*.45f,10}))
            c.text(center-V2{0,8},label,15,0x79b6c5,Align::Center);
    };
    waterName({0,340},"INLAND BASIN");
    waterName({0,2190},"OUTER HARBOR");
    return focus;
}

void atlasMap(Canvas& c, const Game& game, const Chart& map, const Route* route, const StorySite* story) {
    const bool full = game.screen == Screen::Atlas;
    c.rect(map.origin-V2{8,8}, map.size+V2{16,16}, Ink, .28f, 14);
    harbor(c, map);
    if (full) blocks(c, map, *game.city, false);
    const auto streetStart = c.items.size();
    streets(c, map, *game.city, false);
    const auto overlayStart = c.items.size();
    if (route) map.path(c, route->line, 3.5f, Amber);

    const V2 player = map.project(game.player.p.xy());
    const Destination* stop = stopFor(game.selection);
    for (const Destination& district : destinations()) {
        const V2 at = map.project(district.p.xy());
        if (map.contains(at, 10) && &district != stop) marker(c, at, false);
    }
    V2 focus{};
    if (stop) {
        const V2 at = map.project(stop->p.xy());
        const V2 site = story ? map.project(story->p.xy()) : at;
        // A roadside story can be across the water from its signed approach.
        const bool separate = len2(site-at) > 20*20 && map.contains(site, 6);
        if (separate) {
            c.line(at, site, 1, SeaGlass);
            c.rect(site-V2{5,5}, {10,10}, Ink);
            c.rect(site-V2{3,3}, {6,6}, SeaGlass);
        }
        marker(c, at, true);
        const float width = textWidth(stop->name,16)+20;
        const float y = at.y-map.origin.y;
        const bool below = y < 48 || (y < map.size.y-48 && (separate ? site.y : player.y) < at.y);
        V2 label{clamp(at.x-width*.5f,map.origin.x+4,map.origin.x+map.size.x-width-4),
                 at.y + (below ? 14.f : -42.f)};
        // A neighboring district can sit under the caption on narrow maps.
        for (const Destination& neighbor : destinations()) {
            const V2 q = map.project(neighbor.p.xy());
            if (q.y < label.y-7 || q.y > label.y+35 || q.x < label.x-7 || q.x > label.x+width+7)
                continue;
            const float x = q.x < at.x ? q.x+9 : q.x-width-9;
            label.x = clamp(x,map.origin.x+4,map.origin.x+map.size.x-width-4);
        }
        focus = label+V2{width*.5f,14};
    }
    if (full) focus = atlasNames(c,map,stop,player,streetStart,overlayStart,focus);
    if (stop) {
        const V2 size{textWidth(stop->name,16)+20,28};
        c.rect(focus-size*.5f, size, Ink, .9f, 8);
        c.text(focus-V2{0,9}, stop->name, 16, Amber, Align::Center);
    }
    playerMark(c, player, dir(game.player.yaw),.72f);

    const float meters = map.east.x > .19f ? 1000 * MetersPerFoot : .3f * MetersPerMile;
    const float length = meters*map.east.x;
    const V2 key = map.origin+V2{15,map.size.y-19};
    c.rect(key, {length,2}, Silver);
    c.text(key+V2{length+8,-7}, distanceLabel(meters), 14, Paper);
}

void atlas(Canvas& c, const Game& game, bool stacked) {
    const V2 area{std::min(c.width*.9f,1320.f), std::min(c.height*.9f,stacked ? 1050.f : 735.f)};
    const V2 p = (V2{c.width,c.height}-area)*.5f;
    c.glass(p-V2{20,20}, area+V2{40,40}, 22, .62f);
    const Route* route = stopFor(game.selection) ? &preview(game) : nullptr;
    const StorySite* story = nullptr;
    for (const auto& site : stories()) {
        if (static_cast<int>(site.zone) == game.selection) {
            story = &site;
            break;
        }
    }
    const V2 list = p + V2{0,stacked ? area.y-389 : 62};
    const V2 notes = list + (stacked ? V2{288,0} : V2{0,356});
    const float listWidth = stacked ? 252 : 280;
    const V2 mapOrigin = p + (stacked ? V2{0,56} : V2{314,0});
    const V2 mapSize = area - (stacked ? V2{0,470} : V2{314,0});
    atlasMap(c, game, atlasChart(game,mapOrigin,mapSize,route), route, story);
    c.text(p, game.screen == Screen::Routes ? "Routes" : "City atlas", 32, Paper);
    c.text(p+V2{listWidth,12}, "PORT SABLE", 14, Silver, Align::Right);
    for (int i = 0; i <= static_cast<int>(destinations().size()); ++i) {
        const bool selected = i == game.selection;
        const auto* district = stopFor(i);
        const auto name = district ? district->name : "Clear route";
        const auto distance = selected && route && !route->line.empty() ? distanceLabel(route->distance) : "";
        menuRow(c, list+V2{0,float(i)*37}, {listWidth,35}, name, selected, distance, game.nav.destination == i);
    }
    if (story) {
        const float width = stacked ? area.x-288 : listWidth;
        c.text(notes, story->name, 19, SeaGlass);
        paragraph(c, notes+V2{0,30}, story->story, width, 15);
    }
    menuFooter(c, game, {p.x,p.y+area.y-34}, listWidth, route ? "Set route" : "Clear");
}
} // namespace

Canvas drawInterface(const Game& game, float width, float height) {
    Canvas c{width,height,{}};
    if (width <= 0 || height <= 0) return c;

    // Author at a 720-unit short side. Stack the atlas below its map in portrait.
    const bool atlasScreen = game.screen == Screen::Atlas || game.screen == Screen::Routes;
    const bool stacked = atlasScreen && width/height < 1.25f;
    const float scale = stacked ? std::min(width/680, height/1000) : std::min(width,height)/720;
    c.width /= scale;
    c.height /= scale;
    const auto parcels = game.screen == Screen::Atlas ? game.city->lots.size() : 0;
    c.items.reserve(atlasScreen ? 3072+parcels : game.screen == Screen::Drive && game.hud ? 1536 : 128);
    switch (game.screen) {
        case Screen::Photo:
        case Screen::Drive: drive(c,game); break;
        case Screen::Pause: pauseMenu(c,game); break;
        case Screen::Time: timeMenu(c,game); break;
        case Screen::Garage: garage(c,game); break;
        case Screen::Routes:
        case Screen::Atlas: atlas(c,game,stacked); break;
    }
    c.width = width;
    c.height = height;
    for (Draw& item : c.items) {
        item.a *= scale;
        item.b *= scale;
        item.c *= scale;
        if (item.kind != Glyph::Triangle) item.size *= scale;
    }
    return c;
}
} // namespace night

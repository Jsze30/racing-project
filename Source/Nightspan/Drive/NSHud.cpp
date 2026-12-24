#include "NSGame.h"

namespace night {

void Canvas::text(V2 p, std::string_view s, float textHeight, RGB color, Align anchor, float alpha) {
    if (s.empty() || textHeight <= 0 || alpha <= 0) return;
    items.push_back({Glyph::Text, p, {}, {}, color, sat(alpha), textHeight, std::string(s), anchor});
}

void Canvas::line(V2 a, V2 b, float thickness, RGB color, float alpha) {
    if (thickness <= 0 || alpha <= 0 || len2(b-a) == 0) return;
    items.push_back({Glyph::Line, a, b, {}, color, sat(alpha), thickness, {}});
}

void Canvas::rect(V2 topLeft, V2 extent, RGB color, float alpha) {
    if (extent.x <= 0 || extent.y <= 0 || alpha <= 0) return;
    items.push_back({Glyph::Rect, topLeft, extent, {}, color, sat(alpha), 1, {}});
}

void Canvas::tri(V2 a, V2 b, V2 c, RGB color, float alpha) {
    if (alpha <= 0) return;
    items.push_back({Glyph::Triangle, a, b, c, color, sat(alpha), 1, {}});
}

namespace {
constexpr RGB Ink = 0x091218, Paper = 0xf7f5ec, Silver = 0xbbcbd0, Rule = 0x40545e;
constexpr RGB Amber = 0xffc477, SeaGlass = 0x86e4d0;

std::string whole(float value) {
    return std::to_string(static_cast<int>(std::round(value)));
}

std::string distanceLabel(float meters) {
    if (meters < 1000) return whole(std::max(0.f, meters)) + " m";
    const int tenths = static_cast<int>(std::round(meters / 100));
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " km";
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
        if (clip(a.x-origin.x,d.x,size.x) && clip(a.y-origin.y,d.y,size.y))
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

void streets(Canvas& c, const Chart& map, const City& city, bool local) {
    const float radius = .5f * len(map.size)/len(map.east);
    for (const Road& road : city.roads) {
        if (road.path.empty()) continue;
        // By arc length, even the farthest bend must lie within this reach.
        const float reach = radius + .5f * road.length();
        if (local && !road.arc.empty() &&
            len2(road.at(road.length()*.5f).xy()-map.center) > reach*reach) continue;
        float weight = local ? 2.2f : 1.15f;
        RGB color = local ? 0x68808b : 0x4d636e;
        if (road.kind != Street::Local) {
            weight = road.kind == Street::Express ? 2.8f : 1.8f;
            if (local) weight *= 1.8f;
            color = road.kind == Street::Express ? 0xa6b9bf : 0x8199a2;
        }
        if (road.deck == Deck::Tunnel) color = 0x526777;
        map.path(c, road.path, weight, color);
    }
}

void playerMark(Canvas& c, V2 at, V2 forward) {
    for (float radius : {13.f, 10.f}) {
        const V2 f = forward*radius, r = right(f)*.75f;
        const V2 tail = at-f*.72f;
        c.tri(at+f*1.24f, tail+r, tail-r, radius > 10 ? Ink : Paper);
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
    // Navigation's cursor indexes roads. Walk the sampled line from the goal
    // by distance so stacked roads and loops cannot snap to the wrong branch.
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

void miniMap(Canvas& c, const Game& game, V2 bottomLeft) {
    const Vehicle& v = game.player;
    const V2 size{198,134};
    const float scale = lerp(.355f, .218f, smooth(35,130,v.kmh()));
    Chart map{bottomLeft-V2{0,size.y}, size, v.p.xy()+dir(v.yaw)*(20/scale),
              dir(-v.yaw-Pi*.5f)*scale};
    c.rect(map.origin, size, Ink, .89f);
    streets(c, map, *game.city, true);

    const Navigation& nav = game.nav;
    if (const auto* district = stopFor(nav.destination)) {
        remainingRoute(c, map, nav);
        const V2 stop = map.project(district->p.xy());
        if (map.contains(stop, 10)) marker(c, stop, true);
    }
    playerMark(c, map.project(v.p.xy()), {0,-1});
}

void speedometer(Canvas& c, const Vehicle& v, V2 bottomRight) {
    const Spec& model = spec(v.model);
    const V2 size{162,58}, p = bottomRight-size;
    const std::string gear = v.gear < 0 ? "R" : model.ratios[1] == 0 ? "D" : std::to_string(v.gear);
    c.rect(p, size, Ink, .86f);
    c.text(p+V2{78,9}, whole(v.kmh()), 36, Paper, Align::Right);
    c.text(p+V2{85,23}, "km/h", 18, Silver);
    c.text(p+V2{145,23}, gear, 18, Amber, Align::Center);
    c.rect(p+V2{0,55}, {size.x,3}, Rule);
    const float revs = sat(v.rpm/model.redline);
    c.rect(p+V2{0,55}, {size.x*revs,3}, revs > .92f ? Amber : SeaGlass);
}

void guidance(Canvas& c, const Navigation& nav, V2 at) {
    const Destination* destination = stopFor(nav.destination);
    if (!destination || nav.route.line.empty()) return;
    const auto district = destination->name;
    const float angle = std::abs(nav.turnAngle);
    const bool left = nav.turnAngle < 0;
    const std::string_view turn = angle < radians(12) ? "Ahead" :
                                  angle > radians(155) ? "U-turn" :
                                  angle < radians(50) ? (left ? "Bear left" : "Bear right") :
                                  left ? "Left" : "Right";
    const auto meters = nav.turnDistance < 3 ? "Now" : distanceLabel(nav.turnDistance);
    std::string target(district);
    if (nav.remaining > nav.turnDistance+1) target += "   " + distanceLabel(nav.remaining);
    std::string_view street = nav.nextStreet;
    if (street == district) street = {};
    const float width = std::max({222.f, textWidth(street,18)+28, textWidth(target,15)+28,
                                  textWidth(turn,24)+textWidth(meters,24)+44});
    c.rect(at, {width, street.empty() ? 71.f : 95.f}, Ink, .9f);
    c.text(at+V2{14,9}, turn, 24, Amber);
    c.text(at+V2{width-14,9}, meters, 24, Paper, Align::Right);
    if (!street.empty()) c.text(at+V2{14,39}, street, 18, Paper);
    c.text(at+V2{14,street.empty() ? 42.f : 66.f}, target, 15, Silver);
}

void drive(Canvas& c, const Game& game) {
    const V2 inset{c.width*.05f,c.height*.05f};
    if (game.hud) {
        miniMap(c, game, {inset.x,c.height-inset.y});
        speedometer(c, game.player, {c.width-inset.x,c.height-inset.y});
        guidance(c, game.nav, inset);
    }
    const bool holding = game.resetTime > 0 && !game.needResetRelease;
    if (!holding && (game.noticeTime <= 0 || game.notice.empty())) return;
    const std::string_view message = holding ? "Reset vehicle" : std::string_view(game.notice);
    const float alpha = holding ? 1.f : smooth(0,.25f,game.noticeTime);
    const float width = std::max(168.f, textWidth(message,17)+32);
    const bool aboveMap = game.hud && c.width*.9f-width < 420;
    const V2 p{(c.width-width)*.5f, c.height-inset.y-(aboveMap ? 198 : 48)};
    c.rect(p, {width,48}, Ink, .89f*alpha);
    c.text(p+V2{width*.5f,14}, message, 17, Paper, Align::Center, alpha);
    if (holding) c.rect(p+V2{0,45}, {width*sat(game.resetTime),3}, Amber);
}

void menuRow(Canvas& c, V2 p, V2 size, std::string_view label, bool focus,
             std::string_view value = {}, bool active = false) {
    if (focus) outline(c, p, size, Amber, 1.5f);
    float height = size.y < 40 ? 17 : 20;
    const float y = p.y + (size.y-height)*.5f;
    c.text({p.x+13,y}, label, height, focus ? Amber : Paper);
    if (active) c.rect({p.x+13,y+height+2}, {textWidth(label,height)*.84f,1.5f}, SeaGlass);
    c.text({p.x+size.x-13,y+1}, value, height-2, focus ? Amber : Silver, Align::Right);
}

void menuFooter(Canvas& c, V2 at, float width, std::string_view action) {
    c.rect(at, {width,1}, Rule);
    c.text(at+V2{0,14}, action, 15, Paper);
    c.text(at+V2{width,14}, "Esc  Back", 15, Silver, Align::Right);
}

void garage(Canvas& c, const Game& game) {
    const int selected = std::clamp(game.selection, 0, ModelCount-1);
    // Keep the center of the preview clear, including on a tall display.
    const V2 origin{c.width*.05f, c.height >= c.width ? c.height*.05f : (c.height-548)*.5f};
    c.rect(origin, {298,548}, Ink, .94f);
    const V2 p = origin + V2{22,21};
    c.text(p, "Garage", 33, Paper);
    for (int i = 0; i < ModelCount; ++i) {
        const auto model = static_cast<Model>(i);
        menuRow(c, p+V2{0,59.f+float(i)*45}, {254,43}, spec(model).name, i == selected,
                std::to_string(i+1), model == game.player.model);
    }
    const Spec& car = spec(static_cast<Model>(selected));
    paragraph(c, p+V2{0,350}, car.description, 254, 16);
    c.text(p+V2{0,415}, whole(car.mass)+" kg", 17, Paper);
    c.text(p+V2{254,415}, whole(car.redline)+" rpm", 17, Silver, Align::Right);
    menuFooter(c, p+V2{0,470}, 254, "Return  Drive");
}

void pauseMenu(Canvas& c, const Game& game) {
    c.rect({}, {c.width,c.height}, Ink, .72f);
    const V2 p{(c.width-622)*.5f,(c.height-406)*.5f};
    c.text(p, "Paused", 34, Paper);
    constexpr std::string_view options[]{"Resume", "Garage", "City atlas", "Graphics", "Instruments", "Quit"};
    for (int i = 0; i < 6; ++i) {
        std::string_view value;
        if (i == 3) value = game.quality == Quality::Core ? "Core" : "High";
        if (i == 4) value = game.hud ? "On" : "Off";
        menuRow(c, p+V2{0,62.f+float(i)*48}, {274,46}, options[i], game.selection == i, value);
    }
    menuFooter(c, p+V2{0,375}, 274, "Return  Select");

    constexpr std::pair<std::string_view,std::string_view> bindings[]{
        {"Drive / brake","W / S"}, {"Steer","A / D"}, {"Handbrake","Space"}, {"Reverse","R"},
        {"Camera","C"}, {"Rear view","Q"}, {"Photo mode","P"}, {"Garage","G"},
        {"City atlas","M"}, {"Routes","Tab"}, {"Instruments","H"}, {"Reset","Backspace  1 s"}
    };
    c.text(p+V2{348,13}, "CONTROLS", 15, Amber);
    float y = p.y+66;
    for (const auto& [action,key] : bindings) {
        c.text({p.x+348,y}, action, 16, Silver);
        c.text({p.x+622,y}, key, 16, Paper, Align::Right);
        y += 29;
    }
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

void harbor(Canvas& c, const Chart& map) {
    // Sample the world's shoreline once, coalescing identical rows of water.
    static const auto water = [] {
        std::vector<std::pair<V2,V2>> bands;
        constexpr float step = 10;
        for (float y = -2700; y < 2700; y += step) {
            float x = -3200;
            auto wet = [&] { return waterAt({x+step*.5f,y+step*.5f}); };
            while (x < 3200) {
                while (x < 3200 && !wet()) x += step;
                float start = x;
                while (x < 3200 && wet()) x += step;
                if (x == start) break;
                if (!bands.empty() && bands.back().first.x == start &&
                    bands.back().second.x == x && bands.back().second.y == y)
                    bands.back().second.y += step;
                else bands.emplace_back(V2{start,y}, V2{x,y+step});
            }
        }
        return bands;
    }();
    const V2 edge = map.origin+map.size;
    for (const auto& [start,end] : water) {
        const V2 a = map.project(start), b = map.project(end);
        const V2 top{std::max(map.origin.x,a.x),std::max(map.origin.y,a.y)};
        const V2 bottom{std::min(edge.x,b.x),std::min(edge.y,b.y)};
        c.rect(top, bottom-top, 0x0a1a25);
    }
}

void atlasMap(Canvas& c, const Game& game, const Chart& map, const Route* route, const StorySite* story) {
    c.rect(map.origin, map.size, 0x1b3039);
    harbor(c, map);
    streets(c, map, *game.city, false);
    if (route) map.path(c, route->line, 3.5f, Amber);

    const V2 player = map.project(game.player.p.xy());
    const Destination* stop = stopFor(game.selection);
    for (const Destination& district : destinations()) {
        const V2 at = map.project(district.p.xy());
        if (map.contains(at, 10) && &district != stop) marker(c, at, false);
    }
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
        const V2 label{clamp(at.x-width*.5f,map.origin.x+4,map.origin.x+map.size.x-width-4),
                       at.y + (below ? 14.f : -42.f)};
        c.rect(label, {width,28}, Ink, .96f);
        c.text(label+V2{width*.5f,5}, stop->name, 16, Amber, Align::Center);
    }
    playerMark(c, player, dir(game.player.yaw));

    const float meters = map.east.x > .19f ? 250 : 500;
    const float length = meters*map.east.x;
    const V2 key = map.origin+V2{15,map.size.y-19};
    c.rect(key, {length,2}, Silver);
    c.text(key+V2{length+8,-7}, distanceLabel(meters), 14, Paper);
}

void atlas(Canvas& c, const Game& game, bool stacked) {
    c.rect({}, {c.width,c.height}, Ink, .97f);
    const V2 area{std::min(c.width*.9f,1320.f), std::min(c.height*.9f,stacked ? 1050.f : 735.f)};
    const V2 p = (V2{c.width,c.height}-area)*.5f;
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
    menuFooter(c, {p.x,p.y+area.y-34}, listWidth, route ? "Return  Set route" : "Return  Clear");
}
} // namespace

Canvas drawInterface(const Game& game, float width, float height) {
    Canvas c{width,height,{}};
    if (width <= 0 || height <= 0 || game.screen == Screen::Photo) return c;

    // Author at a 720-unit short side. Stack the atlas below its map in portrait.
    const bool atlasScreen = game.screen == Screen::Atlas || game.screen == Screen::Routes;
    const bool stacked = atlasScreen && width/height < 1.25f;
    const float scale = stacked ? std::min(width/680, height/1000) : std::min(width,height)/720;
    c.width /= scale;
    c.height /= scale;
    c.items.reserve(atlasScreen ? 1024 : 128);
    switch (game.screen) {
        case Screen::Drive: drive(c,game); break;
        case Screen::Pause: pauseMenu(c,game); break;
        case Screen::Garage: garage(c,game); break;
        case Screen::Routes:
        case Screen::Atlas: atlas(c,game,stacked); break;
        case Screen::Photo: break;
    }
    c.width = width;
    c.height = height;
    for (Draw& item : c.items) {
        item.a *= scale;
        item.b *= scale;
        item.c *= scale;
        if (item.kind == Glyph::Line || item.kind == Glyph::Text) item.size *= scale;
    }
    return c;
}
} // namespace night

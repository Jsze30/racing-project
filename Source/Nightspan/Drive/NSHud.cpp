#include "NSBayCourse.h"
#include "NSGame.h"
#include "NSSkyport.h"
#include "NSSpeedway.h"
#include "NSWestside.h"
#include <bit>

namespace night {

namespace {
constexpr RGB Ink = 0x0d1219, Paper = 0xf8fbff, Silver = 0xccd4de;
constexpr RGB Amber = 0xffb567, SeaGlass = 0xa8e1e0;
constexpr RGB Cyan = 0x8cf4ec;
}

void Canvas::text(V2 p, std::string_view s, float textHeight, RGB color, Align anchor, float alpha, Typeface face) {
    if (s.empty() || textHeight <= 0 || alpha <= 0) return;
    items.push_back({Glyph::Text, p, {}, {}, color, sat(alpha), textHeight, std::string(s), anchor, face});
}

void Canvas::line(V2 a, V2 b, float thickness, RGB color, float alpha) {
    if (thickness <= 0 || alpha <= 0 || len2(b-a) == 0) return;
    items.push_back({Glyph::Line, a, b, {}, color, sat(alpha), thickness, {}});
}

// Each point represents the same change in engine output. The graduation
// marks and the moving index follow the normal of the dial at that point.
void Canvas::sweep(std::span<const V2> path,float power,RGB color,int divisions) {
    const int count=int(path.size())-1;
    if (count<1 || divisions<1) return;
    const float tip=sat(power)*count;
    for (int i=0;i<count;++i) {
        const V2 a=path[i],b=path[i+1];
        if (tip<i+1) line(a,b,5,Silver,.25f);
        if (tip>i) line(a,lerp(a,b,sat(tip-i)),5,color);
    }
    const auto mark=[&](float pos,float from,float to,float stroke,RGB ink,float alpha) {
        const int i=std::min(int(pos),count-1);
        const V2 at=lerp(path[i],path[i+1],pos-i),out=-right(unit(path[i+1]-path[i]));
        line(at+from*out,at+to*out,stroke,ink,alpha);
    };
    for (int i=0;i<=divisions;++i) {
        const float pos=float(i*count)/divisions;
        const bool major=i%5==0;
        mark(pos,5,major ? 10.f : 8.f,major ? 1.8f : 1.2f,Silver,pos<=tip ? .95f : .60f);
    }
    mark(tip,-5,5,3,Paper,1);
}

void Canvas::rect(V2 topLeft, V2 extent, RGB color, float alpha, float radius) {
    if (extent.x <= 0 || extent.y <= 0 || alpha <= 0) return;
    items.push_back({Glyph::Rect, topLeft, extent, {}, color, sat(alpha), radius, {}});
}

void Canvas::glass(V2 topLeft, V2 extent, float radius, float alpha) {
    if (extent.x <= 0 || extent.y <= 0 || alpha <= 0) return;
    items.push_back({Glyph::Glass, topLeft, extent, {}, Ink, sat(alpha), radius, {}});
}

bool Canvas::overMap(V2 pixel) const {
    const V2 p = pixel-mapOrigin;
    return mapScale > 0 && p.x >= 0 && p.y >= 0 && p.x < mapSize.x && p.y < mapSize.y;
}

const Canvas::Button* Canvas::buttonAt(V2 pixel) const {
    for (auto b=buttons.rbegin(); b!=buttons.rend(); ++b)
        if (b->contains(pixel)) return &*b;
    return nullptr;
}

void Canvas::button(V2 p,V2 size,Action command,int index,bool selected) {
    const Button area{p,size,command,index};
    buttons.push_back(area);
    const bool hover = area.contains(pointer);
    // A thin keyline and a single translucent fill on the parent glass.
    const float radius = std::min(11.f,size.y*.27f);
    const RGB edge = selected ? Cyan : Paper;
    rect(p,size,edge,selected ? .26f : hover ? .21f : .10f,radius);
    rect(p+V2{1,1},size-V2{2,2},selected ? 0x203c45 : 0x141a23,
         hover ? .32f : selected ? .62f : .44f,radius-1);
}

Canvas::Button& Canvas::describe(std::string_view label,std::string_view value,bool main) {
    Button& last=buttons.back();
    last.label=label;
    last.value=value;
    last.main=main;
    return last;
}

Canvas::Button& Canvas::offer(Action command,int index,std::string_view label,std::string_view value,bool main) {
    buttons.push_back({{},{},command,index});
    return describe(label,value,main);
}

void Canvas::playerMark(V2 at,V2 forward,float scale) {
    // Fit every heading inside the atlas's 15-unit edge clearance.
    const V2 f = forward*scale, r = right(f);
    auto layer = [&](float nose, float back, float wing, float cut, RGB left, RGB rightFace) {
        const V2 tip = at+f*nose, tail = at-f*back, notch = at-f*cut;
        tri(tip,tail+r*wing,notch,rightFace);
        tri(tip,notch,tail-r*wing,left);
    };
    layer(12.75f,8,9.75f,4.25f,Ink,Ink);
    layer(9,5,6.5f,2.3f,Paper,Cyan);
}

// Dimmed while that friend has a menu open.
void Canvas::friendMark(V2 at,int seat,bool dimmed) {
    rect(at-V2{9,9},{18,18},Ink,1,9);
    rect(at-V2{7.5f,7.5f},{15,15},Room::colors[seat],dimmed ? .45f : 1.f,7.5f);
    text(at-V2{0,6.8f},std::to_string(seat+1),12.5f,Ink,Align::Center,1,Typeface::Emphasis);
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

} // namespace

std::string distanceLabel(float meters) {
    if (meters < .2f * MetersPerMile) return whole(std::max(0.f, meters) / MetersPerFoot) + " ft";
    const int tenths = static_cast<int>(std::round(meters * 10 / MetersPerMile));
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " mi";
}

namespace {

#include "NSGlyphs.inl"

// Text and hit areas use the same packaged advances. The host rounds to
// display pixels, so leave a little space for hinting at small resolutions.
float textWidth(std::string_view text,float size,Typeface face=Typeface::Label) {
    int advance=0;
    for (unsigned char ch:text) {
        if ((ch&0xc0)==0x80) continue;
        advance+=ch>=32 && ch<127 ? GlyphAdvance[int(face)][ch-32] : 800;
    }
    return size*.00081f*advance;
}

// "WASD", or the four keys side by side.
std::string directions(const Game& game) {
    std::string all;
    bool letters=true;
    const std::array keys{game.key(Action::Prev),game.key(Action::Left),game.key(Action::Next),game.key(Action::Right)};
    for (const auto key:keys) letters&=key.size()==1;
    for (const auto key:keys) all+=(letters || all.empty() ? "" : " ")+std::string(key);
    return all;
}

std::string pairOf(const Game& game,Action first,Action second) {return std::string(game.key(first))+" / "+std::string(game.key(second));}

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
    void segment(Canvas& c, V2 a, V2 b, float weight, RGB color, float alpha = 1) const {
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
            c.line(a+d*lo, a+d*hi, weight, color, alpha);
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

constexpr RGB Basin = 0x103842;

void harbor(Canvas& c, const Chart& map, const City& city) {
    // Shore vertices lie on 10 m rows. Sample inside each band and extend
    // both banks to its edges, so even the narrow tip of the island survives.
    static const auto water = [] {
        std::vector<std::array<V2,4>> strips;
        std::vector<std::pair<V2,V2>> walls;
        std::vector<float> top, bottom, previous, ends;
        auto banks = [](float y, std::vector<float>& row) {
            row.clear();
            bool wet = false;
            // South of the city the sea runs past both sides of the chart.
            if (waterAt({MapLow.x,y})) {
                row.push_back(MapLow.x);
                wet = true;
            }
            for (float x=MapLow.x+32; x<=MapHigh.x; x+=32) {
                if (waterAt({x,y}) == wet) continue;
                float lo = x-32, hi = x;
                for (int i=0; i<16; ++i) {
                    const float mid = (lo+hi)*.5f;
                    if (waterAt({mid,y}) == wet) lo = mid;
                    else hi = mid;
                }
                row.push_back((lo+hi)*.5f);
                wet = !wet;
            }
            if (wet) row.push_back(MapHigh.x);
        };
        constexpr float step = 10;
        for (float y=MapLow.y; y<MapHigh.y; y+=step) {
            banks(y+step*.25f,top);
            banks(y+step*.75f,bottom);
            if (top.size() != bottom.size()) bottom = top;
            for (std::size_t i=0; i<top.size(); ++i) {
                const float dx = (bottom[i]-top[i])*.5f;
                top[i] -= dx;
                bottom[i] += dx;
                for (float x : previous)
                    if (std::abs(top[i]-x)<.01f) top[i] = x;
                if (i && std::abs(top[i]-top[i-1])<.01f) top[i] = top[i-1];
            }
            // The symmetric difference is the horizontal part of the quay.
            ends.resize(previous.size()+top.size());
            std::merge(previous.begin(),previous.end(),top.begin(),top.end(),ends.begin());
            for (std::size_t i=1; i<ends.size(); i+=2)
                if (ends[i]-ends[i-1]>.01f) walls.emplace_back(V2{ends[i-1],y},V2{ends[i],y});
            for (std::size_t i=1; i<top.size(); i+=2) {
                const V2 a{top[i-1],y}, b{top[i],y}, d{bottom[i],y+step}, e{bottom[i-1],y+step};
                // Keep one quad per straight run, even alongside the island.
                auto matches = [&](const auto& strip) {
                    if (len2(strip[3]-a)>0 || len2(strip[2]-b)>0) return false;
                    const float t = step/(y-strip[0].y);
                    return len2(e-a-(a-strip[0])*t)<.0001f && len2(d-b-(b-strip[1])*t)<.0001f;
                };
                auto it = std::find_if(strips.rbegin(),strips.rend(),matches);
                if (it == strips.rend()) strips.push_back({a,b,d,e});
                else { (*it)[2] = d; (*it)[3] = e; }
            }
            previous.swap(bottom);
        }
        for (const auto& strip : strips) {
            if (strip[0].x!=MapLow.x) walls.emplace_back(strip[0],strip[3]);
            if (strip[1].x!=MapHigh.x) walls.emplace_back(strip[1],strip[2]);
        }
        return std::pair{std::move(strips),std::move(walls)};
    }();
    const float scale = len(map.east);
    const float radius = .5f*len(map.size)/scale;
    auto visible = [&](V2 a,V2 b) {
        const float reach = radius+8;
        return std::min(a.x,b.x)<=map.center.x+reach && std::max(a.x,b.x)>=map.center.x-reach &&
               std::min(a.y,b.y)<=map.center.y+reach && std::max(a.y,b.y)>=map.center.y-reach;
    };
    for (const auto& s : water.first) {
        if (!visible({std::min(s[0].x,s[3].x),s[0].y},{std::max(s[1].x,s[2].x),s[2].y})) continue;
        map.fill(c,{map.project(s[0]),map.project(s[1]),map.project(s[2]),map.project(s[3])},Basin);
    }
    // The outer harbor continues past the southern edge of the street grid.
    auto sea = [&](V2 a, V2 b) {
        if (a.x<b.x && a.y<b.y)
            map.fill(c,{map.project(a),map.project({b.x,a.y}),map.project(b),map.project({a.x,b.y})},Basin);
    };
    const V2 reach{radius,radius}, lo = map.center-reach, hi = map.center+reach;
    sea({lo.x,std::max(lo.y,MapHigh.y)},hi);
    sea({lo.x,std::max(lo.y,CityEdge)},{MapLow.x,std::min(hi.y,MapHigh.y)});
    sea({MapHigh.x,std::max(lo.y,CityEdge)},{hi.x,std::min(hi.y,MapHigh.y)});
    if (lo.y<CityEdge && (lo.x<MapLow.x || hi.x>CityEast || lo.y<MapLow.y)) {
        // The hills wrap around the north and both capes. Trace their outer
        // shore once, starting each ray beyond the streets and inner harbor.
        static constexpr V2 base{0,CityEdge};
        static const auto coast = [&city] {
            constexpr int steps = 128;
            std::array<V2,steps+1> points;
            for (int i=0; i<=steps; ++i) {
                const V2 ray = i==steps ? V2{-1,0} : dir(-Pi*i/steps);
                float land = 1/std::max(std::abs(ray.x)/CityEast,-ray.y/(CityEdge-MapLow.y));
                float offshore = Airfield::Pilot::Radius;
                while (offshore-land>2) {
                    const float mid = (land+offshore)*.5f;
                    if (flightSurface(city,base+ray*mid)>0) land=mid;
                    else offshore=mid;
                }
                points[i]=ray*land;
            }
            return points;
        }();
        const float beyond = 1+(len(map.center-base)+radius)/CityEast;
        for (std::size_t i=1; i<coast.size(); ++i) {
            const V2 a=coast[i-1], b=coast[i];
            map.fill(c,{map.project(base+a),map.project(base+b),
                        map.project(base+b*beyond),map.project(base+a*beyond)},Basin);
        }
    }
    // Lay down the whole quay before tracing its edge. Adjacent water
    // strips must not paint over the hairline at a return in the wall.
    auto shoreline = [&](float weight, RGB color) {
        for (const auto& [from,to] : water.second) {
            if (!visible(from,to)) continue;
            const V2 a = map.project(from), b = map.project(to);
            const float margin = .71f*weight+1;
            if (map.contains(a,margin) && map.contains(b,margin)) c.line(a,b,weight,color);
            else {
                const V2 edge = right(unit(b-a))*(weight*.5f);
                map.fill(c,{a-edge,b-edge,b+edge,a+edge},color);
            }
        }
    };
    const float edgeWidth = clamp(.9f+scale*.5f,1,3);
    const float quayWidth = std::min(18.f,scale*8);
    if (quayWidth>edgeWidth+.5f) shoreline(quayWidth,0x21505a);
    shoreline(edgeWidth,0x548d96);
}

// The Skyport's paving, drawn from its site plan.
void airfield(Canvas& c, const Chart& map) {
    using namespace skyport;
    const float radius = .5f*len(map.size)/len(map.east);
    if (map.center.y+radius<Low.y) return;
    constexpr RGB apron = 0x2b3d4a, taxiway = 0x34495a, runway = 0x4a6072, paint = 0xa9bac6;
    auto box = [&](V2 a, V2 b, RGB color) {
        map.fill(c,{map.project(a),map.project({b.x,a.y}),map.project(b),map.project({a.x,b.y})},color);
    };
    box({-1700,ApronLane-22},{1640,ApronLane+22},apron);
    box({Terminal.center.x-530,Terminal.center.y+Terminal.half.y},{Terminal.center.x+530,ApronLane-22},apron);
    box({Hangars.front().center.x-90,Hangars[0].center.y+Hangars[0].half.y},{Hangars.back().center.x+95,ApronLane-22},apron);
    box({-1752,Taxiway-15},{1752,Taxiway+15},taxiway);
    box({-1000,NorthLane-12},{1100,NorthLane+12},taxiway);
    for (float x : InfieldLinks) box({x-20,Runways[0].a.y},{x+20,Runways[1].a.y},taxiway);
    for (float x : NorthLinks) box({x-14,Runways[1].a.y},{x+14,NorthLane},taxiway);
    for (float x : ApronLinks) box({x-LinkHalf,ApronLane},{x+LinkHalf,Taxiway},taxiway);
    for (float x : RunwayLinks) box({x-LinkHalf,Taxiway},{x+LinkHalf,Runways[2].a.y},taxiway);
    for (V2 quarter : {V2{1,1},V2{1,-1},V2{-1,1},V2{-1,-1}}) {
        constexpr int steps = 14;
        const float step = Loop::length()/steps;
        for (int i=0; i<steps; ++i)
            map.fill(c,{map.project(Loop::point(i*step,-Loop::half,quarter)),
                        map.project(Loop::point((i+1)*step,-Loop::half,quarter)),
                        map.project(Loop::point((i+1)*step,Loop::half,quarter)),
                        map.project(Loop::point(i*step,Loop::half,quarter))},runway);
    }
    for (const Runway& r : Runways) {
        const V2 half{0,.5f*Runway::width};
        box(r.a-half,r.b+half,runway);
        map.segment(c,map.project(r.a+V2{60,0}),map.project(r.b-V2{60,0}),clamp(len(map.east)*2.4f,.6f,2),paint);
    }
}

// The Speedway's yards and start line, drawn from its site plan. The track itself comes with the streets.
void raceway(Canvas& c, const Chart& map) {
    using namespace speedway;
    const float radius = .5f*len(map.size)/len(map.east);
    if (map.center.y+radius<Low.y || map.center.x+radius<Low.x) return;
    constexpr RGB yard = 0x2b3d4a, stand = 0x3d5264;
    auto box = [&](Site site, RGB color) {
        const V2 a = site.center-site.half, b = site.center+site.half;
        map.fill(c,{map.project(a),map.project({b.x,a.y}),map.project(b),map.project({a.x,b.y})},color);
    };
    box(Paddock,yard);
    for (const Site& site : Parking) box(site,yard);
    for (const Site& site : Grounds) box(site,yard);
    for (const Band& band : {MainStand,TurnOneStand,TurnFourStand,BackStand,PitBuilding}) {
        constexpr int steps = 12;
        auto corner = [&](int i, float u) {return map.project(trackside(lerp(band.s.from,band.s.to,float(i)/steps),u).xy());};
        for (int i=0; i<steps; ++i)
            map.fill(c,{corner(i,band.u.from),corner(i+1,band.u.from),corner(i+1,band.u.to),corner(i,band.u.to)},stand);
    }
}
void startLine(Canvas& c, const Chart& map) {
    const float half = std::max(speedway::Oval::halfWidth,5/len(map.east));
    map.segment(c,map.project(speedway::Start-V2{0,half}),map.project(speedway::Start+V2{0,half}),
                clamp(len(map.east)*4,1.5f,5),Paper);
}

// The lawns, the lake and the lanes between the streets in the west, drawn from their site plan.
void waterfront(Canvas& c, const Chart& map) {
    using namespace westside;
    const float scale = len(map.east), radius = .5f*len(map.size)/scale;
    if (map.center.x-radius>-600 || map.center.y+radius<-1000) return;
    constexpr RGB lawn = 0x19342f, lane = 0x465e6d;
    auto fill = [&](V2 a, V2 b, V2 d, V2 e, RGB color) {
        map.fill(c,{map.project(a),map.project(b),map.project(d),map.project(e)},color);
    };
    for (const Field& f : Meadows) fill(f.lo,{f.hi.x,f.lo.y},f.hi,{f.lo.x,f.hi.y},lawn);
    for (std::size_t i=1; i+1<ParkLawn.size(); i+=2)
        fill(ParkLawn[0],ParkLawn[i],ParkLawn[i+1],ParkLawn[std::min(i+2,ParkLawn.size()-1)],lawn);
    constexpr int sides = 20;
    auto rim = [](int i) {const V2 d = dir(i*Tau/sides); return Lake+V2{d.x*LakeSize.x,d.y*LakeSize.y};};
    for (int i=0; i<sides; i+=2) fill(Lake,rim(i),rim(i+1),rim(i+2),Basin);
    for (const Lane& l : Lanes) for (int i=1; i<l.count; ++i)
        map.segment(c,map.project(l.path[i-1]),map.project(l.path[i]),std::max(1.6f,2*l.half*scale),lane);
}

// Lot and span ownership is by center. Include neighboring cells for
// geometry that crosses the viewport, including the rotated driving map.
void chartCells(const Chart& map, const City& city, auto visit) {
    const float x = std::abs(map.east.x), y = std::abs(map.east.y);
    const V2 extent{map.size.x*x+map.size.y*y,map.size.x*y+map.size.y*x};
    const V2 reach = extent*(.5f/len2(map.east))+V2{CellSize,CellSize};
    for (int row=cellCoord(map.center.y-reach.y); row<=cellCoord(map.center.y+reach.y); ++row) {
        for (int col=cellCoord(map.center.x-reach.x); col<=cellCoord(map.center.x+reach.x); ++col) {
            const auto cell = city.cells.find(cellKey(col,row));
            if (cell!=city.cells.end()) visit(cell->second);
        }
    }
}

void blocks(Canvas& c, const Chart& map, const City& city, bool local = true) {
    const float scale = len(map.east);
    const float detail = smooth(.13f,.56f,scale);
    const RGB low = mixColor(0x21303d,0x354956,detail);
    const RGB high = mixColor(0x304452,0x506b79,detail);
    auto building = [&](const Lot& lot) {
        const V2 p = map.project(lot.base.xy());
        const V2 size = lot.size*scale;
        const bool landmark = lot.landmark != Landmark::None;
        const float shortSide = std::min(size.x,size.y);
        if (!landmark && shortSide<1) return;
        const float halfDiagonal = .5f*len(size);
        if (!map.contains(p,-halfDiagonal-(local ? 0 : 16))) return;
        const V2 axis = rotate(map.east/scale,lot.yaw);
        const V2 a = axis*(size.x*.5f), b = right(axis)*(size.y*.5f);
        const bool planted = lot.use == Lot::Use::Green;
        if (local || planted) {
            const RGB color = landmark ? 0x497a7c : planted ? 0x1f3f38 : lot.height>65 ? high : low;
            if (map.contains(p,halfDiagonal)) quad(c,p-a-b,p+a-b,p+a+b,p-a+b,color);
            else map.fill(c,{p-a-b,p+a-b,p+a+b,p-a+b},color);
            return;
        }

        // Preserve the surveyed envelope and orientation, including the
        // freestanding towers away from the street frontage.
        const bool aligned = std::min(std::abs(axis.x),std::abs(axis.y))<.00001f;
        auto face = [&](V2 center, V2 u, V2 v, RGB color) {
            const V2 extent{std::abs(u.x)+std::abs(v.x),std::abs(u.y)+std::abs(v.y)};
            const V2 lo = center-extent, hi = center+extent;
            if (map.contains(lo,0) && map.contains(hi,0)) {
                if (aligned) c.rect(lo,extent*2,color);
                else quad(c,center-u-v,center+u-v,center+u+v,center-u+v,color);
            } else if (hi.x>map.origin.x && hi.y>map.origin.y &&
                       lo.x<map.origin.x+map.size.x && lo.y<map.origin.y+map.size.y) {
                map.fill(c,{center-u-v,center+u-v,center+u+v,center-u+v},color);
            }
        };
        const float height = smooth(6,150,lot.height);
        // Keep the small roof silhouettes quiet at city scale so the
        // streets read continuously through the dense market blocks.
        const RGB fill = landmark ? 0x508989 : mixColor(low,high,height);
        if (shortSide<3.5f) {
            face(p,a,b,fill);
            return;
        }

        // Keep the base on the lot. Limit the rise by both screen size
        // and frontage so a high-rise never covers the next street.
        const float depth = std::min({11.f,shortSide*.23f,scale*(1.8f+.095f*lot.height)});
        const V2 lift = V2{-.52f,-1}*depth;
        const V2 roof = p+lift;
        if (shortSide<9) {
            if (depth>.65f) face(p,a,b,0x192b38);
            face(roof,a,b,fill);
            return;
        }
        const V2 x = dot(a,lift)<0 ? a : -a, y = dot(b,lift)<0 ? b : -b;
        auto wall = [&](V2 u,V2 v) {
            const RGB shade = u.x>u.y ? 0x293e4a : 0x1a2c38;
            map.fill(c,{p+u-v,p+u+v,roof+u+v,roof+u-v},shade);
        };
        wall(x,y);
        wall(y,x);
        const float rim = clamp(scale*.38f,.9f,2);
        const RGB lip = landmark ? 0x96c9bf : mixColor(fill,Silver,.1f+.12f*detail);
        face(roof,a,b,lip);
        face(roof,a-axis*rim,b-right(axis)*rim,fill);
        if (shortSide>24 && lot.height>55) {
            // A setback gives tall sites a second, narrower roofline.
            const V2 u = a*.71f, v = b*.66f;
            const V2 crown = roof+lift*.28f;
            face(roof,u,v,0x243e52);
            face(crown,u,v,lip);
            face(crown,u-axis*rim,v-right(axis)*rim,mixColor(fill,Silver,.1f));
        }
    };
    // The islands' open yards lie flat between their buildings, in the color of the Speedway's own.
    chartCells(map,city,[&](const Cell& cell) {
        for (const Lot& yard : cell.yards) {
            if (yard.base.y<CityEdge || (yard.use!=Lot::Use::Court && yard.use!=Lot::Use::Parking) || yard.beneath) continue;
            if (std::min(yard.size.x,yard.size.y)*scale<1) continue;
            const V2 p = map.project(yard.base.xy()), axis = rotate(map.east*.5f,yard.yaw);
            const V2 a = axis*yard.size.x, b = right(axis)*yard.size.y;
            map.fill(c,{p-a-b,p+a-b,p+a+b,p-a+b},0x2b3d4a);
        }
    });
    // The ways through the blocks, once they are wide enough to tell from the gaps.
    if (!local && scale>.28f) chartCells(map,city,[&](const Cell& cell) {
        for (const Lot& way : cell.yards) {
            if (way.use!=Lot::Use::Alley || way.size.y<6) continue;
            const V2 p = map.project(way.base.xy()), axis = rotate(map.east*.5f,way.yaw);
            const V2 a = axis*way.size.x, b = right(axis)*way.size.y;
            map.fill(c,{p-a-b,p+a-b,p+a+b,p-a+b},0x3a515f);
        }
    });
    chartCells(map,city,[&](const Cell& cell) {
        for (const Lot& yard : cell.yards)
            if (yard.use==Lot::Use::Green || (yard.use==Lot::Use::Works && yard.height>5)) building(yard);
        for (int i : cell.lots) building(city.lots[i]);
        if (!local) for (const Lot& tower : cell.towers) building(tower);
    });
}

// Adjacent pieces of a single road can pass both over and under the
// same route. Sort the visible pieces by their actual height at the span.
int chartLayer(const Road& road,int segment) {
    if (road.deck==Deck::Tunnel) return -1;
    if (road.deck==Deck::Ground && road.kind!=Street::Ramp && !road.wide()) return 0;
    const float z = (road.path[segment].z+road.path[segment+1].z)*.5f;
    return 1+int(std::max(0.f,z)/5.f);
}

// Use the same span ownership, paint intervals and junction setbacks as
// the pavement. Only visit cells close enough to contribute visible paint.
void streetPaint(Canvas& c, const Chart& map, const City& city, int layer) {
    const float scale = len(map.east);
    if (scale<1.8f) return;
    const float weight = std::max(1.f,2*Road::stripeHalfWidth*scale);
    auto stroke = [&](V2 a,V2 b,float width,RGB color) {
        // A square cap on both ends would extend each dash and crossing
        // into the next gap. Preserve the surveyed ends even at high zoom.
        const V2 cap = unit(b-a)*(width*.5f);
        if (len2(b-a)>width*width && map.contains(a,width+1) && map.contains(b,width+1))
            c.line(a+cap,b-cap,width,color);
        else {
            const V2 edge = right(cap);
            map.fill(c,{a-edge,b-edge,b+edge,a+edge},color);
        }
    };
    chartCells(map,city,[&](const Cell& cell) {
        for (Span span : cell.spans) {
            const Road& r = city.roads[span.road];
            if (chartLayer(r,span.segment)!=layer || r.kind==Street::Ramp) continue;
            const int i = span.segment;
            const V2 a = r.path[i].xy(), b = r.path[i+1].xy();
            if (!map.contains(map.project((a+b)*.5f),-(r.halfWidth+5)*scale)) continue;
            const float lo = r.arc[i]<16 ? std::max(r.arc[i],junctionSetback(city,r,r.a)) : r.arc[i];
            const float hi = r.length()-r.arc[i+1]<16 ?
                std::min(r.arc[i+1],r.length()-junctionSetback(city,r,r.b)) : r.arc[i+1];
            if (hi<=lo) continue;
            // Interpolate on the same two pavement rows for every stripe.
            // Sampling only their horizontal normals avoids deck banking.
            const V2 u = right(unit(r.tangent(r.arc[i]).xy()));
            const V2 v = right(unit(r.tangent(r.arc[i+1]).xy()));
            auto point = [&](float s,float offset) {
                const float t = (s-r.arc[i])/(r.arc[i+1]-r.arc[i]);
                return map.project(lerp(a+u*offset,b+v*offset,t));
            };
            city.stripes(r,(lo+hi)*.5f,false,[&](float offset,bool amber,float on,float period) {
                auto mark = [&](float start,float end) {
                    if (end<=start) return;
                    stroke(point(start,offset),point(end,offset),weight,amber ? 0xd5c6a8 : 0xc8d8dd);
                };
                if (!period) mark(lo,hi);
                else for (float s=std::floor(lo/period)*period; s<hi; s+=period)
                    mark(std::max(lo,s),std::min(hi,s+on));
            });
        }
        if (layer || scale<3) return;
        for (const Curb& curb : cell.curbs) {
            const V2 a = map.project(curb.a.xy()), b = map.project(curb.b.xy());
            if (!map.contains((a+b)*.5f,-(len(b-a)*.5f+3*scale))) continue;
            map.fill(c,{a,b,map.project(curb.backB.xy()),map.project(curb.backA.xy())},0x3a515f);
            stroke(a,b,clamp(scale*Curb::nose,1,2),0x8096a0);
        }
        for (int id : cell.junctions) {
            const Junction& node = city.nodes[id];
            if (node.roads.size()<3 || !map.contains(map.project(node.p.xy()),-18*scale)) continue;
            const float outer = city.mouth(id)-Junction::setbackFromBar;
            if (outer<=0) continue;
            for (int arm : node.roads) {
                const Road& r = city.roads[arm];
                const V2 axis = r.outwardAxis(id);
                const int count = int((2*r.halfWidth-.25f)/.87f);
                for (int i=0; i<count; ++i) {
                    const V2 edge = node.p.xy()+axis*outer+right(axis)*((i-(count-1)*.5f)*.87f);
                    stroke(map.project(edge),map.project(edge-axis*Junction::crossingWidth),
                           .43f*scale,0xb0c7ce);
                }
            }
        }
    });
}

void streets(Canvas& c, const Chart& map, const City& city, bool local) {
    const float scale = len(map.east);
    const float radius = .5f*len(map.size)/scale;
    auto visible = [&](const Road& road) {
        // The midpoint's arc distance bounds even a winding mountain pass.
        const float mid = road.length()*.5f, reach = radius+mid+road.edgeRadius()+1+5/scale;
        return road.path.size()>1 && len2(road.at(mid).xy()-map.center)<=reach*reach;
    };
    // Simplify each visible centerline once for all passes. Include a gutter
    // for roads whose outer lanes enter the frame before their centerline.
    const float pad = 14*scale+6;
    const V2 gutter{pad,pad};
    const Chart expanded{map.origin-gutter,map.size+gutter*2,map.center,map.east};
    std::vector<bool> nearby;
    if (local || scale>.55f) {
        nearby.resize(city.roads.size());
        chartCells(expanded,city,[&](const Cell& cell) {
            for (Span span : cell.spans) nearby[span.road] = true;
        });
    }
    Canvas lines{};
    lines.items.reserve(!local && scale<.5f ? 1280 : 128);
    std::vector<std::size_t> first, owner;
    std::vector<std::size_t> surface, tunnels;
    std::vector<std::vector<std::size_t>> decks;
    for (std::size_t i=0; i<city.roads.size(); ++i) {
        const Road& r = city.roads[i];
        if (nearby.empty() ? !visible(r) : !nearby[i]) continue;
        for (int start=0, end=1; end<int(r.path.size()); start=end,++end) {
            const int layer=chartLayer(r,start);
            while (end+1<int(r.path.size()) && chartLayer(r,end)==layer) ++end;
            const auto begin=lines.items.size();
            expanded.path(lines,std::span<const V3>(r.path).subspan(start,end-start+1),1,Ink);
            if (begin==lines.items.size()) continue;
            const auto id=first.size();
            first.push_back(begin);
            owner.push_back(i);
            if (layer<0) tunnels.push_back(id);
            else if (!layer) surface.push_back(id);
            else {
                if (layer>=int(decks.size())) decks.resize(layer+1);
                decks[layer].push_back(id);
            }
        }
    }
    first.push_back(lines.items.size());
    auto width = [&](const Road& r) {
        if (local) return r.wide() ? 6.f : r.kind==Street::Avenue || r.kind==Street::Track ? 4.4f : r.kind==Street::Local ? 2.3f : 3.1f;
        const float minimum = r.wide() ? 3.8f : r.kind==Street::Avenue ? 2.3f :
                              r.kind==Street::Local ? 1.25f : 1.85f;
        return std::max(minimum,2*r.halfWidth*scale);
    };
    auto ribbon = [&](std::size_t road, float weight, RGB color) {
        const float half = weight*.5f;
        const Road& r = city.roads[owner[road]];
        const bool raised = chartLayer(r,0)>0;
        const float margin = 1.42f*half+1;
        for (std::size_t i=first[road]; i<first[road+1]; ++i) {
            const Draw& line = lines.items[i];
            const V2 a = line.a, b = line.b;
            if (weight<=(raised ? 10.f : 7.f) && map.contains(a,margin) && map.contains(b,margin)) {
                if (!raised) {
                    c.line(a,b,weight,color);
                    continue;
                }
                // Feather narrow decks too. Keep the casing and fill ends
                // aligned so a higher span cannot cut a dark bar across
                // its own approach when it changes elevation bands.
                if (len2(b-a)>weight*weight) {
                    const V2 trim = unit(b-a)*std::max(0.f,half-.5f);
                    c.line(a+trim,b-trim,weight,color);
                    continue;
                }
            }
            // Wide roads share an edge at every bend. Clip the pavement
            // itself so oblique spans end flush against the glass.
            const V2 normal = right(unit(b-a));
            auto join = [&](const Draw& other) {
                const V2 n = right(unit(other.b-other.a));
                return (normal+n)*(half/std::max(1.f,1+dot(normal,n)));
            };
            const bool before = road>0 && owner[road-1]==owner[road];
            const bool after = road+1<owner.size() && owner[road+1]==owner[road];
            const V2 u = (i>first[road] || before) && len2(lines.items[i-1].b-a)<.01f ?
                         join(lines.items[i-1]) : normal*half;
            const V2 v = (i+1<first[road+1] || after) && len2(lines.items[i+1].a-b)<.01f ?
                         join(lines.items[i+1]) : normal*half;
            map.fill(c,{a-u,b-v,b+v,a+u},color);
        }
    };

    // Dashes follow the actual portals. Anchor their phase to the road,
    // so dragging the chart never makes a tunnel crawl across the water.
    for (auto i : tunnels) {
        const Road& r = city.roads[owner[i]];
        const float w = local ? 4.4f : width(r);
        ribbon(i,w+2,0x10212c);
        ribbon(i,w,0x354e5d);
        const float dash = clamp(.38f*w,1.2f,4);
        const V2 start = map.project(r.path.front().xy());
        const V2 axis = unit(map.project(r.path.back().xy())-start);
        const float step = std::max(12.f,12*scale);
        for (auto j=first[i]; j<first[i+1]; ++j) {
            const Draw& line = lines.items[j];
            const float lo = dot(line.a-start,axis), hi = dot(line.b-start,axis);
            for (float s=std::floor(lo/step)*step; s<hi; s+=step) {
                const float a = std::max(s+dash*.5f,lo), b = std::min(s+step*.55f-dash*.5f,hi);
                if (b>a) map.segment(c,start+axis*a,start+axis*b,dash,0xa4bcc5);
            }
        }
    }

    // All casings precede their fills, leaving street junctions open.
    const float close = smooth(.38f,1.8f,scale);
    for (auto i : surface) {
        const Road& r = city.roads[owner[i]];
        if (local) continue;
        const float walk = (r.edgeRadius()-r.halfWidth)*scale;
        ribbon(i,width(r)+2*std::max(.85f,walk),mixColor(0x101f29,0x3a515f,close));
    }
    for (bool avenue : {false,true}) {
        for (auto i : surface) {
            const Road& r = city.roads[owner[i]];
            if ((r.kind==Street::Avenue)!=avenue) continue;
            const RGB color = avenue ? 0xa2b6c0 : r.kind==Street::Track ? 0xc6d4db : r.kind==Street::Ridge ? 0x849eac : 0x698392;
            ribbon(i,width(r),mixColor(color,avenue ? 0x5a7381 : 0x465e6d,close));
        }
    }
    if (!local) streetPaint(c,map,city,0);
    // Each level gets its own underlay, carriageway and lane paint. This
    // keeps crossings separate without closing up same-level intersections.
    for (int layer=1;layer<int(decks.size());++layer) {
        const auto& routes=decks[layer];
        if (routes.empty()) continue;
        for (auto i : routes) {
            const Road& r=city.roads[owner[i]];
            const float border=r.wide() ? (local ? 3.f : std::max(3.f,scale*1.6f)) : 2.f;
            ribbon(i,width(r)+border,Ink);
        }
        for (auto i : routes) {
            const Road& r=city.roads[owner[i]];
            const bool ramp=r.kind==Street::Ramp;
            const RGB deck=mixColor(0xb1ccd0,0xace8d6,smooth(2,26,float(layer)));
            ribbon(i,width(r),ramp ? mixColor(0x91b4bb,0x597983,close) : mixColor(deck,0x587984,close));
        }
        // Keep the divider continuous through same-level ramp mouths.
        for (auto i : routes) {
            const Road& r=city.roads[owner[i]];
            if (r.wide() && width(r)>=5) ribbon(i,local ? 1.4f : std::max(1.f,scale*2),0x345562);
        }
        if (!local) streetPaint(c,map,city,layer);
    }
}

void marker(Canvas& c, V2 p, bool focused) {
    const float r = focused ? 8.f : 5.f;
    auto disk = [&](float radius,RGB color,float alpha) {
        c.rect(p-V2{radius,radius},{radius*2,radius*2},color,alpha,radius);
    };
    if (focused) disk(r+5,Amber,.18f);
    disk(r+2,Ink,1);
    disk(r,focused ? Amber : Paper,1);
    disk(r-2.5f,Ink,1);
    if (focused) disk(2,Amber,1);
}

void remainingRoute(Canvas& c, const Chart& map, const Navigation& nav) {
    // Walk back from the goal so loops cannot snap to the wrong branch.
    const std::span<const V3> line = nav.route.line;
    if (line.size() < 2) return;
    const auto startStroke = c.items.size();
    float remaining = nav.remaining;
    std::size_t first = line.size()-1;
    while (first > 0 && remaining > 0) {
        const V3 end = line[first], start = line[first-1];
        const float length = len(end-start);
        if (remaining < length) {
            const V2 here = lerp(end.xy(), start.xy(), remaining/length);
            map.segment(c, map.project(here), map.project(end.xy()), 7, Ink);
            break;
        }
        remaining -= length;
        --first;
    }
    map.path(c, line.subspan(first), 7, Ink);
    // Reuse the clipped centerline. Paint all bends over the entire
    // casing, keeping the route continuous through tight switchbacks.
    const auto endStroke = c.items.size();
    for (auto i=startStroke; i<endStroke; ++i)
        c.line(c.items[i].a,c.items[i].b,4,Amber);
}

constexpr V2 MiniMapSize{246,154}, GaugeSize{198,102};
float gaugeWidth(const Game& game) {return game.pilot.active ? 300.f : game.skipper.active ? 230.f : GaugeSize.x;}

constexpr RGB MiniMapYellow = 0xffda38;

// A target on a map, or the place on its rim in the target's direction.
struct Sighting {
    static constexpr float Pad=10;
    V2 at,way;
    bool beyond=false;
    Sighting(const Chart& map,V2 from,V2 target) {
        const V2 delta=target-from, before=from-map.origin-V2{Pad,Pad}, after=map.origin+map.size-from-V2{Pad,Pad};
        const float scale=std::max({delta.x/after.x,delta.y/after.y,-delta.x/before.x,-delta.y/before.y});
        way=unit(delta,{0,-1});
        beyond=scale>1;
        at=from+delta/std::max(1.f,scale);
    }
    // Keep the bearing readable even when the player almost covers the target.
    void rival(Canvas& c,V2 from,RGB color,float radius=5.f) const {
        if (beyond) return arrow(c,color);
        const V2 p=len2(at-from)<17*17 ? from+unit(at-from,way)*17 : at;
        const float rim=radius+2;
        c.rect(p-V2{rim,rim},{2*rim,2*rim},Ink,1,rim);
        c.rect(p-V2{radius,radius},{2*radius,2*radius},color,1,radius);
    }
    void arrow(Canvas& c,RGB color,float alpha=1) const {
        const V2 side=right(way);
        c.tri(at+way*10,at-way*5+side*9,at-way*5-side*9,Ink);
        c.tri(at+way*7,at-way*3+side*6,at-way*3-side*6,color,alpha);
    }
};

using MapMarks = std::vector<std::pair<int,Sighting>>; // Room seat or race position in the pack.

// Separate tightly packed markers while keeping the player and gate in place.
MapMarks mapMarks(const Chart& map,const Game& game,V2 from,V2 player,const Sighting* gate=nullptr) {
    MapMarks marks;
    const Race& race=game.race;
    const int count=gate ? race.pack : race.company;
    marks.reserve(count);
    for (int i=0; i<count; ++i) {
        const auto& r=race.rivals[i];
        if (gate) {
            if (!r.here || r.progress.finish>0) continue;
        } else if (!r.person() || (race.active && race.mode==Race::Mode::Chase && i==race.foe && !race.chaseTarget())) continue;
        const Sighting mark(map,from,map.project(game.sightOf(i).first.xy()));
        if (gate && mark.beyond) continue;
        marks.emplace_back(gate ? i : game.room.seat(i),mark);
    }
    const float spacing=gate ? 12.f : 15.f;
    const bool protect=gate && (gate->beyond || len2(gate->at-player)>18*18);
    const V2 pad{Sighting::Pad,Sighting::Pad}, low=map.origin+pad, high=map.origin+map.size-pad;
    for (int pass=0; pass<12; ++pass) for (std::size_t i=0; i<marks.size(); ++i) {
        V2& p=marks[i].second.at;
        for (std::size_t j=0; j<i; ++j) {
            V2& q=marks[j].second.at;
            const V2 push=unit(p-q,dir(float(i)))*std::max(0.f,.5f*(spacing-len(p-q)));
            p+=push;
            q-=push;
        }
        if (protect) p+=unit(p-gate->at,right(gate->way))*std::max(0.f,12-len(p-gate->at));
        p+=unit(p-player,marks[i].second.way)*std::max(0.f,17-len(p-player));
        p={clamp(p.x,low.x,high.x),clamp(p.y,low.y,high.y)};
    }
    return marks;
}

void friendMark(Canvas& c,const Game& game,int seat,const Sighting& mark) {
    const auto& r=game.race.rivals[game.room.slot(seat)];
    const bool menu=r.feed.menu && r.out()==Mode::Road;
    if (mark.beyond) mark.arrow(c,Room::colors[seat],menu ? .45f : 1.f);
    else c.friendMark(mark.at,seat,menu);
}

constexpr RGB JumpOrange = 0xff7a45;

void jumpShape(Canvas& c,V2 at,V2 forward,float size,float rim,RGB color) {
    const V2 side=right(forward)*(7.25f*size+rim), neck=at-forward*(1.5f*size-.3f*rim), foot=at-forward*(7*size+rim);
    c.tri(at+forward*(9.5f*size+1.8f*rim),neck+side,neck-side,color);
    quad(c,neck-side,neck+side,foot+side,foot-side,color);
}

// A ramp from above: drive in over the bar and take off at the tip.
void jumpMark(Canvas& c,V2 at,V2 forward,float size=1,RGB edge=Ink) {
    jumpShape(c,at,forward,size,2*size,edge);
    jumpShape(c,at,forward,size,0,JumpOrange);
    const V2 gap=at-forward*(2.5f*size), side=right(forward)*(7.25f*size);
    c.line(gap-side,gap+side,2*size,Ink);
}

// Phosphor Mountains Fill on its 256-unit grid.
void parkMark(Canvas& c,V2 at) {
    const auto point = [&](float x,float y) {return at+(V2{x,y}-V2{128,118})/16;};
    c.tri(point(0,208),point(88,58),point(177,208),JumpOrange);
    c.tri(point(64,120),point(88,80),point(112,120),Ink);
    quad(c,point(156,132),point(187,89),point(256,208),point(157,208),JumpOrange);
    c.line(point(148,132),point(177,184),1,Ink);
    c.rect(point(140,28),{3,3},JumpOrange,1,1.5f);
}

// Phosphor's Garage Fill.
void garageMark(Canvas& c, V2 at, float size, RGB color) {
    const auto point = [&](V2 p) {return at+(p-V2{128,118.5f})*(size/256);};
    c.tri(point(GarageRoof[0]),point(GarageRoof[1]),point(GarageRoof[2]),color);
    // A hair of overlap closes the seams between the pieces.
    for (const auto& [a,b] : GarageWalls) c.rect(point(a)-V2{.15f,.15f},(b-a)*(size/256)+V2{.3f,.3f},color);
}

// Phosphor Airplane Fill, with the same orientation on the map and at the hangar.
void planeMark(Canvas& c,V2 at,float size,RGB color,V2 forward={0,-1}) {
    const auto point=[&](float x,float y) {return at+(right(forward)*(x-128)+forward*(128-y))*(size/256);};
    for (float side:{-1.f,1.f}) {
        const auto half=[&](float x,float y) {return point(128+x*side,y);};
        quad(c,half(0,44),half(28,44),half(28,186),half(0,186),color);
        quad(c,half(27,89),half(112,132),half(112,176),half(27,161),color);
        quad(c,half(0,184),half(28,184),half(48,206),half(0,206),color);
        quad(c,half(0,205),half(48,205),half(48,240),half(0,224),color);
    }
    const float radius=28*size/256;
    c.rect(point(128,44)-V2{radius,radius},{2*radius,2*radius},color,1,radius);
}

// Phosphor Sailboat Fill in straight lines, upright on the map.
void boatMark(Canvas& c,V2 at,float size,RGB color) {
    const auto point=[&](float x,float y) {return at+V2{x-128,y-128}*(size/256);};
    c.tri(point(116,20),point(116,140),point(20,140),color);
    c.tri(point(136,56),point(216,140),point(136,140),color);
    quad(c,point(16,160),point(240,160),point(196,220),point(60,220),color);
}

// The player's own boat from above, with its bow in the way it points.
void bowMark(Canvas& c,V2 at,float size,RGB color,V2 forward) {
    const auto point=[&](float x,float y) {return at+(forward*x+right(forward)*y)*(size/2);};
    c.tri(point(1,0),point(.1f,.42f),point(.1f,-.42f),color);
    quad(c,point(.11f,-.42f),point(.11f,.42f),point(-.9f,.32f),point(-.9f,-.32f),color);
}

// Hangar 3 and the dock carry the sign of what waits there.
void padMark(Canvas& c,V2 at,float size,int pad,RGB color,RGB craft) {
    if (pad==HangarPad) planeMark(c,at,size,craft);
    else if (pad==DockPad) boatMark(c,at,size,craft);
    else garageMark(c,at,size,color);
}
// In a plane or boat their own pad there counts.
V2 padPlace(const Game& game,int pad) {
    return pad==Game::homePad(game.mode()) ? game.craftPad().p.xy() : GaragePads[pad].pad.p.xy();
}

// Two-unit checks and a solid yellow hem at both map scales.
void raceFlag(Canvas& c,V2 at,RGB color,int columns) {
    const float half = columns+2.f;
    const V2 top = at-V2{half,half};
    c.rect(top,{2,2*half},color);
    c.rect(top+V2{2,0},{2*half-2,8},color);
    for (int y=0; y<3; ++y)
        for (int x=y%2; x<columns; x+=2)
            c.rect(top+V2{3.f+2*x,1.f+2*y},{2,2},Ink);
}

// The ramps, the gates of the slalom and the speed trap on the bay.
void bayMarks(Canvas& c, const Chart& map) {
    for (const auto& ramp : bay::Ramps) {
        const V2 at=map.project(ramp.toe), forward=unit(map.project(ramp.toe+dir(ramp.yaw)*10)-at);
        if (map.contains(at,9)) jumpMark(c,at,forward,.75f);
    }
    const auto dot = [&](V2 p) {
        const V2 at=map.project(p);
        if (!map.contains(at,4)) return;
        c.rect(at-V2{2.5f,2.5f},{5,5},Ink,1,2.5f);
        c.rect(at-V2{1.5f,1.5f},{3,3},Paper,1,1.5f);
    };
    for (const auto& gate : bay::Slalom) dot(gate.p);
    const V2 a=map.project(bay::SpeedTrap[0]), b=map.project(bay::SpeedTrap[1]);
    if (map.contains(a,6) && map.contains(b,6)) {
        const V2 reach=unit(b-a)*std::max(5.f,.5f*len(b-a)), middle=(a+b)*.5f;
        c.line(middle-reach,middle+reach,5,Ink);
        c.line(middle-reach,middle+reach,2.5f,Amber);
    }
}

void miniMapPads(Canvas& c, const Chart& map, const Game& game, V2 car) {
    std::array<V2,Jumps.size()> marks;
    for (std::size_t i=0; i<marks.size(); ++i) {
        const V2 marker=Jumps[i].marker(),direction=Jumps[i].direction;
        const V2 at=map.project(marker), delta=at-car;
        // Close to a ramp its mark waits just clear of the car's arrow instead of hiding under it.
        marks[i]=len2(delta)<28*28 ? car+unit(delta,{0,-1})*28 : at;
        if (!map.contains(at,9)) continue;
        constexpr float size=.75f;
        const V2 forward=unit(map.project(marker+direction*10)-at);
        jumpShape(c,marks[i],forward,size,4*size,Ink);
        jumpMark(c,marks[i],forward,size,Paper);
    }
    if (game.race.active) return; // In a Chase a ramp is a way out, a race is not.
    // The Breakwater pad and district are only 20 m apart. Offset the
    // flag when necessary, leaving its leader on the actual entry lane.
    const auto* goal = game.nav.goal();
    auto clear = [&](V2 p) {
        if (!map.contains(p,9) || len2(p-car)<21*21) return false;
        for (V2 mark : marks)
            if (len2(p-mark)<17*17) return false;
        if (goal) return len2(p-map.project(goal->p.xy()))>21*21;
        for (const Destination& district : destinations())
            if (len2(p-map.project(district.p.xy()))<17*17) return false;
        return true;
    };
    constexpr V2 offsets[]{{0,0},{23,0},{-23,0},{0,-23},{0,23},{19,19},{-19,19},{19,-19},{-19,-19}};
    // Reserve the existing garage and park spots before fitting flags around them.
    // Draw all leaders first so they never cross the artwork.
    std::vector<V2> pads;
    const auto place = [&](V2 world,bool flag=false) {
        const V2 anchor = map.project(world);
        if (!map.contains(anchor,0)) return;
        for (V2 offset : offsets) {
            if (!flag && offset.x!=0 && offset.y!=0) break;
            const V2 p = anchor+offset;
            if (!clear(p)) continue;
            if (flag && std::any_of(pads.begin(),pads.end(),[&](V2 other) {
                return std::abs(p.x-other.x)<19 && std::abs(p.y-other.y)<19;
            })) continue;
            if (len2(offset)>0) {
                map.segment(c,anchor,p,3,Ink);
                map.segment(c,anchor,p,1.5f,MiniMapYellow);
            }
            pads.push_back(p);
            break;
        }
    };
    std::array<int,GaragePads.size()> shown{};
    for (int i=0; i<int(GaragePads.size()); ++i) {
        const auto slot=pads.size();
        place(padPlace(game,i));
        if (slot<pads.size()) shown[slot]=i;
    }
    const auto parkBegin = pads.size();
    for (const auto& park : StuntParks) place(park.marker());
    const auto flagBegin = pads.size();
    for (const auto& course : game.city->courses) if (course.pad.road>=0) place(course.pad.p.xy(),true);
    for (auto i=flagBegin; i<pads.size(); ++i) {
        const V2 p = pads[i];
        c.rect(p-V2{7,7},{14,10},Ink);
        c.rect(p-V2{7,0},{4,7},Ink);
        raceFlag(c,p,MiniMapYellow,4);
    }
    for (std::size_t i=0; i<flagBegin; ++i) {
        const V2 p = pads[i];
        c.rect(p-V2{10,10},{20,20},Ink,1,5);
        if (i<parkBegin) padMark(c,p,18,shown[i],MiniMapYellow,MiniMapYellow);
        else parkMark(c,p);
    }
}

V2 miniMap(Canvas& c, const Game& game, V2 bottomLeft) {
    if (game.race.active && !game.race.craft && !game.race.tag()) {
        return raceMap(c,game,bottomLeft);
    }
    const Vehicle& v = game.player;
    const V2 origin = bottomLeft-V2{0,MiniMapSize.y};
    c.glass(origin,MiniMapSize,21,.68f);
    const bool flying=game.pilot.active,sailing=game.skipper.active;
    const bool racing=game.race.active && game.race.craft;
    const V2 size=MiniMapSize-V2{18,(flying || sailing) && !racing && !game.nav.goal() ? 18.f : 40.f};
    float scale=flying ? lerp(.077f,.023f,smooth(0,980,v.p.z)*.45f+smooth(0,220,game.pilot.plane.speed)*.55f)
                       : lerp(.175f,.135f,smooth(40,145,v.kmh()));
    if (racing) {
        // A drone can pass several gates under the aircraft symbol at the
        // cruising zoom. Keep the next two or three gates ahead in view.
        const Course& course=*game.race.craft;
        const float spacing=course.length()/course.checkpoints.size();
        scale=std::max(scale,std::min(.72f,(game.race.tag() ? 54.f : 31.f)/spacing));
    }
    const float ahead = v.gear < 0 ? -16 : 24;
    Chart map{origin+V2{9,9}, size, v.p.xy()+dir(v.yaw)*(ahead/scale),
              dir(-v.yaw-Pi*.5f)*scale};
    // Keep the ground tone stable over bright concrete and headlamps.
    c.rect(map.origin-V2{3,3},size+V2{6,6},0x0b1721,.84f,10);
    harbor(c, map, *game.city);
    airfield(c, map);
    raceway(c, map);
    waterfront(c, map);
    if (!flying) blocks(c, map, *game.city);
    streets(c, map, *game.city, !flying);
    startLine(c, map);

    const V2 car = map.project(v.p.xy());
    const Navigation& nav = game.nav;
    if (flying || sailing) {
        const auto* goal=nav.goal();
        if (sailing && !racing) bayMarks(c,map);
        if (goal || racing) {
            const auto& race=game.race;
            const V2 to=racing ? game.craftTarget().xy() : goal->p.xy();
            const RGB accent=racing ? race.tag() ? 0xff886c : MiniMapYellow : Amber;
            const Sighting target(map,car,map.project(to));
            if (racing && !race.tag() && !race.finished()) {
                const Course& course=*race.craft;
                const int count=int(course.checkpoints.size());
                for (int i=race.player.next;i<std::min(race.player.next+5,count*course.laps-1);++i) {
                    const V2 a=map.project(course.route.line[i%count+1].xy());
                    const V2 b=map.project(course.route.line[(i+1)%count+1].xy());
                    map.segment(c,a,b,6,Ink);
                    map.segment(c,a,b,3,Cyan,.90f);
                    if (map.contains(b,5)) c.rect(b-V2{3,3},{6,6},Cyan);
                }
            }
            map.segment(c,car,target.at,4,Ink);
            map.segment(c,car,target.at,2,accent);
            if (racing && !race.tag() && !race.finished())
                for (const auto& [index,mark]:mapMarks(map,game,car,car,&target)) mark.rival(c,car,0xff8064,3.5f);
            if (racing && race.tag()) target.rival(c,car,accent);
            else if (target.beyond) target.arrow(c,accent);
            else if (len2(target.at-car)>18*18) {
                if (!racing) marker(c,target.at,true);
                else {
                    c.rect(target.at-V2{6,6},{12,12},Ink,1,6);
                    c.rect(target.at-V2{4,4},{8,8},accent,1,4);
                }
            }
            const V2 label=bottomLeft-V2{0,25};
            const auto name=racing ? race.craft->name : std::string_view(goal->name);
            const float height=std::min(17.f,144/textWidth(name,1,Typeface::Emphasis));
            c.text(label+V2{14,(17-height)*.5f},name,height,accent,Align::Left,1,Typeface::Emphasis);
            c.text(label+V2{MiniMapSize.x-14,0},distanceLabel(len(to-v.p.xy())),17,Paper,Align::Right);
        }
        if (flying) {
            planeMark(c,car,28,Ink);
            planeMark(c,car,22,Paper);
        } else {
            bowMark(c,car,30,Ink,{0,-1});
            bowMark(c,car,23,Paper,{0,-1});
        }
        return MiniMapSize;
    }
    if (game.race.active) {
        const Race& race=game.race;
        const bool target=race.chaseTarget();
        if (target && race.elapsed>=race.launch()) remainingRoute(c,map,race.chaseNav);
        miniMapPads(c,map,game,car);
        if (!race.event) {
            const bool chase=race.mode==Race::Mode::Chase;
            const RGB color=chase ? MiniMapYellow : 0xff8064;
            for (int i=0;i<race.pack;++i) {
                const auto& rival=race.rivals[i];
                if (chase ? !target || i!=race.foe : !rival.here || rival.progress.finish>0) continue;
                const V2 position=chase ? game.visibleRival(i).p.xy() : rival.car.p.xy();
                Sighting(map,car,map.project(position)).rival(c,car,color);
            }
        }
    } else if (const auto* destination = nav.goal()) {
        remainingRoute(c, map, nav);
        const V2 stop = map.project(destination->p.xy());
        if (destination->seat<0 && map.contains(stop, 10)) marker(c, stop, true);
    } else {
        for (const Destination& district : destinations()) {
            const V2 stop = map.project(district.p.xy());
            if (map.contains(stop,7) && len2(stop-car) > 22*22) marker(c,stop,false);
        }
    }
    if (!game.race.active) miniMapPads(c,map,game,car);
    for (const auto& [seat,mark] : mapMarks(map,game,car,car)) friendMark(c,game,seat,mark);
    c.playerMark(car, {0,-1});

    constexpr std::string_view bearings[]{"E","SE","S","SW","W","NW","N","NE"};
    const int headingIndex = int(std::lround(wrapAngle(v.yaw)*8/Tau)) + 8;
    std::string_view address = zoneName(zoneAt(v.p.xy()));
    // At crossings a side street can support the tires for a few frames.
    // Keep the displayed street aligned with the route through the junction.
    const auto& city = *game.city;
    const Hit here = routeMatch(city, v.p, v.travelHeading(), city.sample(v.p,v.road));
    if (here.valid()) {
        const Road& road = city.roads[here.road];
        // Out on the airfield the nearest street can be a quarter of a mile away.
        const bool beside = std::abs(here.offset) < road.halfWidth+30;
        if (beside && road.kind != Street::Ramp && !road.name.empty()) address = road.name;
    }
    const V2 label = bottomLeft-V2{0,25};
    c.line(label+V2{36,3},label+V2{36,15},1,Silver,.36f);
    c.text(label+V2{20,0},bearings[headingIndex%8],17,Cyan,Align::Center,1,Typeface::Emphasis);
    const float height = std::min(17.f,138/textWidth(address,1));
    c.text(label+V2{45,(17-height)*.54f},address,height,Paper);
    c.text(label+V2{MiniMapSize.x-14,0},timeLabel(game),17,Silver,Align::Right,1,Typeface::Display);
    return MiniMapSize;
}

void speedDigit(Canvas& c, V2 at, int digit) {
    c.text(at,std::to_string(digit),74,Paper,Align::Center,1,Typeface::Display);
}

void revCounter(Canvas& c, V2 origin, float revs, float limit) {
    // Equal distances represent equal RPM changes around the gear and along the straight.
    constexpr float radius = 35, bend = radius*radians(130), length = bend+130;
    auto point = [&](float fraction, float inset = 0.f) {
        const float distance = fraction*length-bend;
        const V2 tangent = dir(std::min(distance,0.f)/radius);
        return origin+V2{50,51}+V2{std::max(distance,0.f),0}-right(tangent)*(radius-inset);
    };

    auto trace = [&](float from, float to, RGB unlit, RGB lit) {
        const V2 a = point(from), b = point(to);
        if (revs < to) c.line(a,b,4,unlit);
        if (revs > from) c.line(a,revs >= to ? b : point(revs),4,lit);
    };
    constexpr int steps = 18;
    constexpr float arc = bend/length;
    for (int i=0; i<steps; ++i)
        trace(arc*i/steps,arc*(i+1)/steps,0x46575f,Cyan);
    trace(arc,limit-.12f,0x46575f,Cyan);
    trace(limit-.12f,limit-.04f,0x976745,Amber);
    trace(limit-.04f,1,0xa74939,0xff7056);

    for (int i=0; i<=10; ++i) {
        const float fraction = i*.1f;
        c.line(point(fraction,-5),point(fraction,i%5 == 0 ? -9.f : -7.f),
               1.25f,Silver,fraction <= revs ? .9f : .48f);
    }
    c.line(point(revs,-5),point(revs,5),2.5f,Paper);
}

// The nitro bottle. What is still being earned lies past the charge, paler until it is safe, and flashes once it is.
void nitroBar(Canvas& c, const Game& game, V2 at) {
    constexpr V2 size{166,5};
    constexpr RGB Blue = 0x6fa8ff;
    const Vehicle& v = game.player;
    int won = Moment::NearMiss;
    for (int kind = Moment::NearMiss; kind <= Moment::Start; ++kind) {
        const double time = game.moments[kind].time;
        if (time > game.moments[won].time) won = kind;
    }
    const float age = float(std::min(60.,game.seconds-game.moments[won].time));
    const auto part = [&](float from, float to, RGB color, float alpha) {
        from = sat(from); to = sat(to);
        if (to > from) c.rect(at+V2{size.x*from,0},{size.x*(to-from),size.y},color,alpha);
    };
    part(0,1,0x46575f,1);
    part(v.nitro,v.nitro+std::max(0.f,v.earning.drift)+v.earning.wake,Blue,.42f);
    part(0,v.nitro,v.burn > 0 ? 0xd6e8ff : Blue,1);
    part(v.nitro-game.moments[won].value,v.nitro,Paper,1.f-smooth(.15f,.6f,age));
}

void speedometer(Canvas& c, const Game& game, V2 bottomRight) {
    const Vehicle& v = game.player;
    const Spec& model = spec(v.model);
    const V2 origin = bottomRight-GaugeSize;
    c.glass(origin,GaugeSize,21,.68f);
    const bool upshift = v.gear > 0 && !model.electric && std::size_t(v.gear)<model.ratios.size()
                         && model.ratios[v.gear]>0;
    // NSDynamics shifts at 96% of redline. Single speeds and top gear run to the limiter.
    const float limit = upshift ? .96f : 1.f;
    const float revs = sat(v.rpm/model.redline);
    revCounter(c,origin,revs,limit);

    const std::string gear = v.gear < 0 ? "R" : model.ratios[1] == 0 ? "D" : std::to_string(v.gear);
    const bool shift = upshift && revs >= limit-.06f;
    const RGB gearColor = shift || revs >= 1 ? 0xff7056 : v.gear < 0 ? Amber : Cyan;
    c.text(origin+V2{41,28},gear,43,gearColor,Align::Center,1,Typeface::Display);

    // Fixed advances keep adjacent digits steady as the speed changes.
    int speed = std::clamp(int(std::round(v.mph())),0,999);
    constexpr float pitch = 38;
    const int digits = speed >= 100 ? 3 : speed >= 10 ? 2 : 1;
    const V2 units = origin+V2{120+pitch*(digits-1)*.5f,6};
    for (int i=0; i<digits; ++i) {
        speedDigit(c,units-V2{pitch*i,0},speed%10);
        speed /= 10;
    }
    c.text(origin+V2{120,65},"mph",17,Silver,Align::Center,1,Typeface::Emphasis);
    nitroBar(c,game,origin+V2{16,88});
}

} // namespace

void guidance(Canvas& c, const Navigation& nav, V2 at, std::string_view caption, RGB color) {
    const Destination* destination = nav.goal();
    if (!destination || nav.route.line.empty()) return;
    const float angle = std::abs(nav.turnAngle);
    const bool left = nav.turnAngle < 0;
    const bool straight = angle < radians(12), back = angle > radians(155);
    const bool bear = angle < radians(50);
    const std::string_view turn = straight ? "Ahead" : back ? "U-turn" :
                                  bear ? (left ? "Bear left" : "Bear right") :
                                  left ? "Left" : "Right";
    const auto turnDistance = nav.turnDistance < 3 ? "Now" : distanceLabel(nav.turnDistance);
    // In Chase the tag already gives the direct gap. Keep just the road distance to the turn here.
    const bool chase=!caption.empty();
    std::string target(chase ? caption : std::string_view(destination->name));
    const float total = nav.remaining+nav.quay();
    if (!chase && total > nav.turnDistance+1) target += "   " + distanceLabel(total);
    std::string_view street = nav.nextStreet;
    if (!chase && street == destination->name) street = {};
    const float width = std::max({chase ? 256.f : 222.f, textWidth(street,18)+28, textWidth(target,15)+28,
                                  textWidth(turn,24)+textWidth(turnDistance,24)+80});
    c.glass(at, {width, street.empty() ? 71.f : 95.f}, 18, chase ? .76f : .57f);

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
    c.text(at+V2{14,street.empty() ? 42.f : 66.f}, target, 15, color);
}

namespace {

// In the middle between the map and the gauge, or above them when that is too narrow, and at the bottom of the pause menu.
struct MusicPlace { V2 middle; float width; bool aboveMap; };
MusicPlace musicPlace(const Canvas& c, const Game& game) {
    constexpr float least = 300, most = 376;
    const V2 inset{c.width*.05f,c.height*.05f};
    const float middle = c.width*.5f;
    MusicPlace road{{middle,c.height-inset.y-.5f*Music::Height},std::min(most,c.width-2*inset.x),false};
    if (game.hud) {
        const V2 map = game.race.active && !game.race.craft && !game.race.tag() ? V2{raceMapSide(c),raceMapSide(c)} : MiniMapSize;
        const float left = inset.x+map.x+12, right = c.width-inset.x-gaugeWidth(game)-12;
        const float centered = 2*std::min(middle-left,right-middle);
        if (centered >= least) road.width = std::min(most,centered);
        else if (right-left >= least) road = {{(left+right)*.5f,road.middle.y},std::min(most,right-left),false};
        else {
            road.middle.y -= map.y+12;
            road.aboveMap = true;
        }
    }
    const float dock = game.music.dock.x;
    const V2 menu{middle,c.height-Music::Margin-.5f*Music::Height};
    return {lerp(road.middle,menu,dock),lerp(road.width,std::min(most,c.width-124),dock),road.aboveMap};
}

void drive(Canvas& c, const Game& game) {
    const V2 inset{c.width*.05f,c.height*.05f};
    const bool instruments = game.screen == Screen::Drive && game.hud;
    const Spawn& garage = game.city->garage;
    const auto key = [&](Action command) { return std::string(game.key(command,Keys::Road)); };
    const bool inBay = game.player.road == garage.road;
    const bool craft = game.mode()!=Mode::Road;
    V2 mapSize{};
    if (instruments) {
        mapSize = miniMap(c, game, {inset.x,c.height-inset.y});
        if (!craft) speedometer(c, game, {c.width-inset.x,c.height-inset.y});
    }
    if (game.pilot.active && game.screen==Screen::Drive) flightHud(c,game);
    if (game.skipper.active && game.screen==Screen::Drive) boatHud(c,game);
    const bool event = game.race.active || (game.screen==Screen::Drive && (game.nearbyRace()>=0 || (!craft && game.nearbyGarage()>=0)));
    if (game.race.active && game.race.craft) craftRaceHud(c,game);
    else if (event) raceHud(c,game);
    const auto music = musicPlace(c,game);
    musicBar(c,game,music.middle,music.width);
    if (game.race.intro() || game.race.finished()) return;
    if (instruments && !craft && !event) guidance(c, game.nav, inset);
    // Between the map and the speedometer, or above them when that is too narrow.
    const float afterMap = inset.x + mapSize.x + 12;
    const float available = c.width - inset.x - gaugeWidth(game) - 12 - afterMap;
    const auto bottom = [&](float width) {
        const bool aboveMap = instruments && width > available;
        const float x = (c.width-width)*.5f;
        const float overMusic = aboveMap==(instruments && music.aboveMap) ? game.music.lift() : 0;
        return V2{instruments && !aboveMap ? std::clamp(x,afterMap,afterMap+available-width) : x, c.height-inset.y-48-(aboveMap ? mapSize.y+12 : 0)-overMusic};
    };
    // A race that friends are in stays on offer for a while, and in the Play together menu after that.
    const auto call = game.invitation();
    const bool calling = game.screen==Screen::Drive && (game.awaiting() || (call && (!call->running || call->wait > 0)));
    const float offerWidth = std::min(RaceWidth,available);
    const V2 offer = bottom(offerWidth);
    if (calling) invitation(c,game,offer,48,.8f,offerWidth);
    // A course shows the reset beside its other calls.
    const bool holding = game.resetTime > 0 && !game.needResetRelease && (!game.race.active || game.race.tag() || game.race.craft);
    // Let the fire warning and any failed repair explain themselves first.
    const Damage& damage = game.player.damage;
    const bool counting = instruments && !craft && !game.player.overboard && damage.onFire() && game.noticeTime <= 0;
    // A new invitation can arrive while the previous cancellation is still on screen.
    if (calling && call && !call->running && !holding && !counting) return;
    const float fromBay = len(game.player.p - garage.p);
    const bool firstDrive = !counting && !calling && instruments && !craft && !game.race.active && inBay && fromBay < 5 && game.noticeTime <= 0;
    // Someone else's fire, as long as this car stands where it will throw it.
    float near = 0;
    if (instruments && !craft && !game.player.overboard && !counting && !calling && game.noticeTime <= 0) {
        const auto watch = [&](const Damage& other, V3 p) { if (len2(p-game.player.p) < Damage::BlastRadius*Damage::BlastRadius && other.fuse() > 0) near = std::max(near,float(other.fireTicks)); };
        for (const TrafficCar& car : game.traffic.cars) watch(car.damage,car.p);
        for (std::size_t i = 0; i < game.race.opponents() && !game.race.active; ++i) if (game.race.rivals[i].here) watch(game.race.rivals[i].car.damage,game.race.rivals[i].car.p);
    }
    // The last jump, for as long as nothing else needs this line.
    const float landed = float(std::min(60.,game.seconds-game.moments[Moment::Air].time));
    const bool jump = instruments && !game.pilot.active && !holding && !counting && !calling && !near && game.noticeTime <= 0 && landed < 2;
    std::string hint;
    std::string_view message = game.notice;
    if (holding) message = game.pilot.active ? (skyport::rotorcraft(game.pilot.plane.craft) ? "Return to pad" : "Return to runway") : craft ? "Reset boat" : "Reset vehicle";
    else if (counting) {
        const int left = 1+int((Damage::FireTicks-1-damage.fireTicks)*FixedDt);
        hint = "Explosion in "+std::to_string(left)+" s";
        if (const auto repair=key(Action::Repair); !repair.empty() && (!game.race.active || game.race.repair))
            hint += "    "+repair+"  Repair";
        message = hint;
    } else if (near) {
        hint = "Explosion nearby in "+std::to_string(1+int((Damage::FireTicks-1-near)*FixedDt))+" s";
        message = hint;
    } else if (jump) {
        const auto& flown = game.player.flown;
        const int tenths = int(std::lround(10*flown.time));
        hint = std::to_string(tenths/10)+"."+std::to_string(tenths%10)+" s    "+distanceLabel(flown.distance)+"    "+distanceLabel(flown.rise)+" high";
        if (flown.rings) hint += "    Through the ring";
        message = hint;
    } else if (firstDrive) {
        const bool pad = game.gamepad;
        const auto gas = key(Action::Prev), brake = key(Action::Next);
        const auto steer = pad ? "Left stick" : key(Action::Left)+" / "+key(Action::Right);
        const auto help = key(Action::Pause)+"  Help";
        hint = game.player.gear < 0
            ? "Hold "+gas+" to brake and drive forward"
            : gas+"  Drive    "+brake+"  Brake / reverse    "+steer+"  Steer    "+
              (pad ? help : key(Action::Atlas)+"  Map");
        // Keep the launch hint between the map and speedometer, clear of the car.
        if (textWidth(hint,17)+32 > available) {
            if (game.player.gear < 0)
                hint = gas+"  Drive forward";
            else if (available >= 440)
                hint = gas+"  Drive    "+brake+"  Brake    "+(pad ? "" : steer+"  Steer    ")+help;
            else
                hint = (pad ? gas+" / "+brake : directions(game))+"    "+help;
        }
        message = hint;
    } else if (game.noticeTime <= 0 || message.empty()) {
        return;
    }
    const float alpha = holding || counting || near ? 1.f : jump ? smooth(0,.12f,landed)*smooth(2,1.7f,landed) : firstDrive ? smooth(5,2,fromBay) :
        smooth(0,.25f,game.noticeTime);
    const float maxWidth = firstDrive || jump ? available : c.width*.9f;
    const Typeface face = jump ? Typeface::Display : Typeface::Label;
    const float size = std::min(jump ? 24.f : 17.f,(maxWidth-32)/textWidth(message,1,face));
    const float width = std::max(168.f, textWidth(message,size,face)+32);
    V2 p = bottom(width);
    if (calling && p.y == offer.y) p.y -= 60;
    c.glass(p, {width,48}, 16, .57f*alpha);
    c.text(p+V2{width*.5f,24-size*.59f}, message, size, Paper, Align::Center, alpha, face);
    if (holding) c.rect(p+V2{16,39}, {(width-32)*sat(game.resetTime),3}, Amber, 1, 1);
}

// The title of a menu. The phone shows it as well.
void menuTitle(Canvas& c, V2 p, std::string_view title, float size = 36, Align anchor = Align::Left) {
    c.title = title;
    c.text(p,title,size,Paper,anchor,1,Typeface::Display);
}

// Without a value there is room for the key of this row.
void menuRow(Canvas& c, V2 p, V2 size, std::string_view label, bool focus,
             std::string_view value = {}, bool active = false, int index = -1,
             Action action = Action::Select, std::string_view key = {}) {
    // Keep the list on a single pane. Only the current choice is raised.
    c.buttons.push_back({p,size,action,index});
    c.describe(label,value);
    if (value.empty()) value = key;
    const bool hover=c.buttons.back().contains(c.pointer);
    if (focus || hover) c.rect(p,size,Paper,focus ? .92f : .12f,10);
    const float desired = size.y < 40 ? 18 : 20;
    const float room = size.x-26-(value.empty() ? 0 : textWidth(value,desired-2)+12);
    const Typeface weight=focus ? Typeface::Emphasis : Typeface::Label;
    const float height = std::min(desired, room/std::max(1.f,textWidth(label,1,weight)));
    const float y = p.y + size.y*.5f - height*.54f;
    c.text({p.x+13,y}, label, height, focus ? Ink : active ? Cyan : Paper,Align::Left,1,weight);
    c.text({p.x+size.x-13,y+1}, value, height-2, focus ? 0x364353 : Silver, Align::Right);
}

void menuAction(Canvas& c, V2 p, V2 size, Action command, std::string_view label,
                std::string_view key, float keyHeight = 14, bool enabled = true) {
    const auto first=c.items.size();
    const bool primary=command==Action::Teleport || command==Action::Confirm;
    if (primary) {
        c.buttons.push_back({p,size,command,-1});
        c.rect(p,size,Paper,c.buttons.back().contains(c.pointer) ? 1.f : .90f,11);
    } else {
        c.button(p,size,command);
    }
    c.describe(label,{},primary).off=!enabled;
    const float y = p.y + size.y*.5f;
    const float badgeWidth = std::max(22.f,keyWidth(key,keyHeight)+12.f);
    const float h = std::min(18.f,(size.x-28.f-badgeWidth)/textWidth(label,1,Typeface::Emphasis));
    const V2 badge=p+V2{size.x-badgeWidth-8.f,(size.y-23)*.5f};
    const RGB fg=primary ? Ink : Paper;
    c.text({p.x+12,y-h*.54f}, label, h, fg, Align::Left, 1, Typeface::Emphasis);
    c.rect(badge,{badgeWidth,23},fg,primary ? .10f : .12f,6);
    keyMark(c,badge+V2{badgeWidth*.5f,11.5f},key,keyHeight,fg,.9f);
    if (!enabled) for (auto i=first;i<c.items.size();++i) c.items[i].alpha*=.45f;
}

void menuFooter(Canvas& c, const Game& game, V2 at, float width, std::string_view action, bool enabled = true) {
    const float split = width*.56f;
    menuAction(c, at, {split,38}, Action::Confirm, action, game.key(Action::Confirm),14,enabled);
    menuAction(c, at+V2{split+8,0}, {width-split-8,38}, Action::Back, "Back", game.key(Action::Back));
}

void adjustmentHints(Canvas& c, const Game& game, V2 at, float width) {
    c.text(at, game.gamepad ? "D-pad up/down" : pairOf(game,Action::Prev,Action::Next)+"   Move", 15, Silver);
    c.text(at+V2{width,0}, (game.gamepad ? "D-pad left/right" : pairOf(game,Action::Left,Action::Right))+"   Adjust", 15, Silver, Align::Right);
}

// A forward-leaning R with an open bowl. Leave the space clear on real vehicles.
void racingMark(Canvas& c,V2 center,RGB color) {
    const auto pt=[&](float x,float y) {return center+V2{x-8.5f-.3f*(y-8),y-8}*.85f;};
    quad(c,pt(0,0),pt(14,0),pt(17,3),pt(0,3),color);
    quad(c,pt(13,3),pt(17,3),pt(17,7),pt(13,7),color);
    quad(c,pt(0,7),pt(17,7),pt(14,10),pt(0,10),color);
    quad(c,pt(0,10),pt(4,10),pt(4,16),pt(0,16),color);
    quad(c,pt(7,10),pt(13,10),pt(19,16),pt(13,16),color);
}

// To the class before and the one after, at both ends of their row.
void classArrows(Canvas& c,const Game& game,V2 row,float width,float side) {
    for (const bool left:{true,false}) {
        const Action command=left ? Action::PrevClass : Action::NextClass;
        const auto key=game.key(command);
        const V2 pos=row+V2{left ? 0.f : width-side,0};
        c.button(pos,{side,34},command);
        c.describe(left ? "Previous class" : "Next class");
        const float way=left ? -1.f : 1.f;
        const V2 center=pos+V2{side*.5f,17};
        if (!key.empty()) keyMark(c,center-V2{way*8,0},key,14,Paper);
        // Phosphor CaretLeft and CaretRight, bold.
        const V2 caret=center+V2{key.empty() ? 0.f : way*12,0};
        for (float y:{-5.f,5.f}) c.line(caret+V2{-way*3,y},caret+V2{way*3,0},2,Paper);
    }
}

void garageHeader(Canvas& c,const Game& game,V2 title,float width) {
    const Mode offer=game.offers();
    menuTitle(c,title,offer!=Mode::Road ? GaragePads[Game::homePad(offer)].name : "Garage");
    const V2 at=title+V2{0,42};
    const Model model=Model(game.selection);
    const bool hangar=offer==Mode::Plane;
    const std::pair<Action,std::string_view> tabs[]{
        {Action::Cars,"Cars"},{Action::Bikes,"Bikes"},{Action::Craft,offer==Mode::Boat ? "Boats" : skyport::familyName(skyport::Family::Plane)},
        {Action::Drones,skyport::familyName(skyport::Family::Drone)},{Action::Helicopters,skyport::familyName(skyport::Family::Helicopter)}
    };
    const int count=hangar ? 5 : offer==Mode::Boat ? 3 : 2;
    const int current=game.planeMenu() ? 2+int(skyport::family(game.planeChoice())) :
                      game.craftMenu()==Mode::Boat ? 2 : spec(model).bike ? 1 : 0;
    // With the vehicle given, the other tabs and classes only show where it stands.
    const bool given=game.choosing() && game.page().given();
    const auto fade=[&](std::size_t button,std::size_t item) {
        for (;button<c.buttons.size();++button) c.buttons[button].off=true;
        for (;item<c.items.size();++item) c.items[item].alpha*=.45f;
    };
    for (int i=0;i<count;++i) {
        const auto [command,label]=tabs[i];
        // The three aircraft share a second row. Leave the full name of the helicopter tab room.
        const bool flying=hangar && i>=2;
        const float tabWidth=flying ? width*(i==4 ? .42f : .29f) : width/(hangar ? 2 : count);
        const V2 pos=at+(flying ? V2{width*.29f*(i-2),37} : V2{tabWidth*i,0});
        const bool active=i==current;
        const auto button=c.buttons.size(),item=c.items.size();
        c.buttons.push_back({pos,{tabWidth,35},command,-1});
        c.describe(label);
        if (active) c.note=label;
        const bool hover=c.buttons.back().contains(c.pointer);
        const RGB color=active ? Cyan : hover ? Paper : Silver;
        const bool next=i==(current+1)%count;
        const auto key=game.gamepad ? (next ? game.key(Action::NextType) : std::string_view{}) : game.key(command);
        const float badgeWidth=std::max(22.f,keyWidth(key,14)+8.f);
        const float hint=key.empty() ? 0.f : badgeWidth+(flying ? 4.f : 8.f);
        const float letter=std::min(flying ? 16.f : 18.f,(tabWidth-hint-6)/textWidth(label,1,Typeface::Emphasis));
        const float total=textWidth(label,letter,Typeface::Emphasis)+hint;
        const V2 begin=pos+V2{(tabWidth-total)*.5f,5};
        c.text(begin+V2{0,(18-letter)*.55f},label,letter,color,Align::Left,1,Typeface::Emphasis);
        if (!key.empty()) {
            const V2 badge=begin+V2{total-badgeWidth,-1};
            c.rect(badge,{badgeWidth,22},color,.12f,5);
            keyMark(c,badge+V2{badgeWidth*.5f,11},key,14,color);
        }
        c.rect(pos+V2{0,33},{tabWidth,2},active ? Cyan : Paper,active ? 1.f : hover ? .55f : .16f);
        if (given && !active) fade(button,item);
    }
    const V2 row=at+V2{0,hangar ? 82.f : 45.f};
    const float side=hangar ? 43.f : 50.f;
    const auto classes=game.garageClasses();
    const int grade=game.garageClass(game.garagePick());
    c.note+=" / ";
    c.note+=classes[grade];
    const bool words=game.craftMenu()!=Mode::Road; // A word takes the room it needs, letters share it evenly.
    float letter=words ? 17 : 19;
    if (words) {
        float units=0;
        for (const auto name:classes) units+=textWidth(name,1,Typeface::Emphasis);
        letter=std::min(letter,(width-2*side-14*classes.size())/units);
    }
    const auto wide=[&](std::string_view name) {return words ? textWidth(name,letter,Typeface::Emphasis) : 0.f;};
    float spare=width-2*side;
    for (const auto name:classes) spare-=wide(name);
    V2 p=row+V2{side,0};
    for (int i=0;i<int(classes.size());++i) {
        const float span=wide(classes[i])+spare/classes.size();
        const auto button=c.buttons.size(),item=c.items.size();
        c.buttons.push_back({p,{span,34},Action::SetClass,i});
        const bool hover=c.buttons.back().contains(c.pointer);
        if (i==grade || hover) c.rect(p+V2{3,0},{span-6,34},i==grade ? Cyan : Paper,i==grade ? 1.f : .13f,8);
        c.text(p+V2{span*.5f,words ? 7.f : 6.f},classes[i],letter,i==grade ? Ink : Paper,Align::Center,1,Typeface::Emphasis);
        if (given && i!=grade) fade(button,item);
        p.x+=span;
    }
    const auto button=c.buttons.size(),item=c.items.size();
    classArrows(c,game,row,width,side);
    if (given) fade(button,item);
}

void garage(Canvas& c, const Game& game) {
    constexpr float width=GarageWidth-44;
    constexpr V2 size{GarageWidth,652};
    const float below=game.room.together() ? 40 : 0; // With room for the notice.
    const V2 origin{garageInset(c.width),(c.height-size.y-below)*.5f};
    const V2 p=origin+V2{22,20};
    c.glass(origin,size,23,.68f);
    const Mode craft=game.craftMenu();
    const bool crafts=craft!=Mode::Road;
    const int selected=game.garagePick();
    garageHeader(c,game,p,width);
    std::array<int,std::max(ModelCount,Game::MostCraft)> shown{};
    int count=0,position=0;
    for (int i=0;i<game.garageRows();++i) {
        if (!game.garageIncludes(i)) continue;
        if (i==selected) position=count;
        shown[count++]=i;
    }
    const bool hangar=game.offers()==Mode::Plane;
    const int capacity=hangar ? 7 : 8;
    const float listHeight=37.f*capacity;
    const int rows=std::min(count,capacity);
    const int first=std::clamp(position-(rows-1)/2,0,count-rows);
    const float step=listHeight/(crafts ? capacity : rows);
    const V2 list=p+V2{0,hangar ? 188.f : 151.f};
    c.text(list+V2{0,-23},(game.gamepad ? "D-pad up/down" : pairOf(game,Action::Prev,Action::Next))+"   Browse",15,Silver);
    c.text(list+V2{width,-25},std::to_string(position+1)+" / "+std::to_string(count),17,Silver,Align::Right,1,Typeface::Display);
    for (int row=0;row<count;++row) {
        const int i=shown[row];
        std::string_view name;
        bool original,active=false;
        if (crafts) {
            const auto entry=Game::listing(craft,i);
            active=game.mode()==craft && game.craft(craft)==i;
            name=entry.name;
            original=entry.original;
        } else {
            const Spec& entry=spec(Model(i));
            name=entry.name;
            original=!entry.real;
            active=entry.model==game.garageModel();
        }
        if (row<first || row>=first+rows) c.offer(Action::Select,i,name);
        else {
            const V2 at=list+V2{0,(row-first)*step};
            const float span=count>rows ? width-9 : width;
            menuRow(c,at,{span,step-2},name,i==selected,{},active,i);
            if (original) racingMark(c,at+V2{span-22,step*.5f-1},i==selected ? Ink : Cyan);
        }
        if (original) c.buttons.back().value="R";
    }
    if (count>rows) {
        const float track=rows*step-2;
        const V2 rail=list+V2{width-2,0};
        c.rect(rail,{2,track},Paper,.13f,1);
        c.rect(rail+V2{0,track*first/count},{2,track*rows/count},Paper,.76f,1);
    }

    const V2 info=p+V2{0,407};
    c.rect(list+V2{0,listHeight+5},{width,1},Paper,.17f);
    std::array<std::string,2> facts;
    if (crafts) {
        const auto entry=Game::listing(craft,selected);
        facts={distanceLabel(entry.length)+" long",distanceLabel(entry.width)+(craft==Mode::Boat ? " wide" : " span")};
    } else {
        const Spec& car=spec(Model(selected));
        constexpr float KilogramsPerPound=.45359237f;
        facts={whole(car.mass/KilogramsPerPound)+" lb",whole(car.redline)+" rpm"};
    }
    c.text(info+V2{0,57},facts[0],20,Paper,Align::Left,1,Typeface::Display);
    c.text(info+V2{width,57},facts[1],20,Paper,Align::Right,1,Typeface::Display);
    const V2 paint=info+V2{0,89};
    c.button(paint,{35,36},Action::Left);
    c.button(paint+V2{width-35,0},{35,36},Action::Right);
    for (const bool left:{true,false}) {
        const auto key=game.gamepad ? left ? "Left" : "Right" : game.key(left ? Action::Left : Action::Right);
        const float height=std::min(15.f,33/textWidth(key,1,Typeface::Emphasis));
        c.text(paint+V2{left ? 17.5f : width-17.5f,18-.6f*height},key,height,Paper,Align::Center,1,Typeface::Emphasis);
    }
    const int finishes=crafts ? LiveryCount : FinishCount;
    const float stride=(width-84)/finishes;
    for (int i=0;i<finishes;++i) {
        const RGB color=craft==Mode::Plane ? planeColor(game.planeChoice(),i) : crafts ? boatColor(Vessel(selected),i) : paintColor(Model(selected),i);
        const V2 at=paint+V2{42.f+stride*i,0};
        c.buttons.push_back({at,{stride,36},Action::Paint,i});
        c.describe("Color",std::to_string(color));
        const bool current=i==game.previewFinish;
        if (current || c.buttons.back().contains(c.pointer))
            c.rect(at+V2{1,2},{stride-2,32},Paper,current ? 1.f : .5f,8);
        c.rect(at+V2{3,4},{stride-6,28},Ink,.88f,6);
        c.rect(at+V2{5,6},{stride-10,24},color,1,5);
    }
    c.text(info+V2{0,137},game.gamepad ? "Right stick   Orbit" : "Drag to orbit",15,Silver);
    c.text(info+V2{width,137},game.gamepad ? pairOf(game,Action::ZoomOut,Action::ZoomIn)+"   Zoom" : "Scroll to zoom",15,Silver,Align::Right);
    menuFooter(c,game,info+V2{0,166},width,craft==Mode::Plane ? "Fly" : crafts ? "Launch" : game.choosing() ? "Choose" : "Drive");
    if (crafts) abilities(c,game,craft,selected);
    else abilities(c,game,Model(selected));
    if (game.room.together()) menuNotice(c,game,origin,size);
}

void phoneMenu(Canvas& c, const Game& game) {
    const auto& phone = game.phone;
    const bool pairing = phone.phase == Phone::Pairing && phone.side;
    const bool linked = phone.phase == Phone::Paired;
    const V2 size{490, pairing ? 548.f : 250.f};
    const V2 origin = (V2{c.width,c.height}-size)*.5f;
    const V2 p = origin + V2{size.x/2,0};
    c.glass(origin,size,22,.77f);
    menuTitle(c,p+V2{0,25},"Phone controller",34,Align::Center);
    if (pairing) {
        c.text(p+V2{0,72},"Connect both devices to the same Wi-Fi.",18,Silver,Align::Center);
        // Leave a four-module quiet zone. The canvas snaps rectangle edges
        // to pixels so the code stays sharp at fractional Retina scales.
        const float unit = 318.f/(phone.side+8);
        const V2 center = p+V2{0,266};
        const V2 corner = center-V2{1,1}*(phone.side*unit*.5f);
        c.rect(center-V2{161,161},{322,322},0xffffff,1,12);
        for (int y=0; y<phone.side; ++y) {
            const auto* scan = phone.modules.data()+y*phone.side;
            for (int x=0; x<phone.side;) {
                if (!scan[x]) { ++x; continue; }
                const int left=x++;
                while (x<phone.side && scan[x]) ++x;
                c.rect(corner+V2{left*unit,y*unit},{(x-left)*unit,unit},0x070a0c);
            }
        }
        c.text(p+V2{0,445},"Scan with your camera, then tap Start.",20,Paper,Align::Center);
    } else {
        std::string_view line, hint;
        switch (phone.phase) {
            case Phone::Paired:
                line="Phone connected";
                hint="Use your phone to start driving.";
                break;
            case Phone::NoNetwork:
                line="No local network";
                hint="Connect this Mac to Wi-Fi and try again.";
                break;
            case Phone::Expired:
                line="Code expired";
                hint="Get a new code to pair your phone.";
                break;
            case Phone::Failed:
                line="Can't start the phone controller";
                hint="Check local network access in System Settings.";
                break;
            case Phone::Disconnected:
                line="Phone disconnected";
                hint="Scan a new code to reconnect.";
                break;
            default:
                line="Preparing your code...";
                break;
        }
        c.text(p+V2{0,90},line,23,linked ? SeaGlass : Paper,Align::Center);
        c.text(p+V2{0,131},hint,18,Silver,Align::Center);
    }
    const auto at = origin+V2{24,size.y-61};
    if (pairing || phone.phase==Phone::Starting)
        menuAction(c,at,{size.x-48,38},Action::Back,"Cancel",game.key(Action::Back));
    else
        menuFooter(c,game,at,size.x-48,linked?"Disconnect":"New code");
}

constexpr std::string_view QuickTPLabel="Quick TP to Friend";

void quickTPRow(Canvas& c,const Game& game,V2 at,V2 size,std::uint8_t targets) {
    const auto others=game.room.members&~(1u<<game.room.self);
    const bool one=std::has_single_bit(targets);
    std::string value;
    if (one) value=game.room.name(std::countr_zero(targets));
    else if (targets) value=std::to_string(std::popcount(targets))+" available";
    else if (!others) value="Waiting for players";
    else if (std::has_single_bit(others)) value=game.travelBlock(std::countr_zero(others));
    else value="Unavailable";
    const bool narrow=textWidth(QuickTPLabel,15,Typeface::Emphasis)+textWidth(value,16)+38>size.x;
    // A tap from an older picture still refers to the pictured seat. The list has its own action.
    const auto action=one ? Action(int(Action::Pick1)+std::countr_zero(targets)) : Action::Select;
    menuRow(c,at,size,narrow ? "Quick TP" : QuickTPLabel,game.selection==QuickTPRow,value,targets!=0,QuickTPRow,action);
    // The phone identifies a friend only by seat, as on the Play together page.
    c.describe(QuickTPLabel,one ? Room::plain(std::countr_zero(targets)) : !targets && others ? "Unavailable" : value).off=!targets;
}

void quickTPMenu(Canvas& c,const Game& game) {
    const auto& room=game.room;
    const int count=std::popcount(room.members&~(1u<<room.self));
    constexpr float width=390, pitch=46;
    const V2 size{width+40,20+54+pitch*std::max(count,1)+16+38+20};
    const V2 origin=(V2{c.width,c.height}-size)*.5f;
    c.glass(origin,size,21,.68f);
    V2 at=origin+V2{20,20};
    menuTitle(c,at,QuickTPLabel,32);
    at.y+=54;
    if (!count) c.text(at+V2{0,10},"Waiting for players",18,Silver);
    for (int seat=0;seat<Room::Seats;++seat) {
        if (seat==room.self || !room.member(seat)) continue;
        const auto blocked=game.travelBlock(seat);
        const auto value=blocked.empty() ? distanceLabel(len(game.friendCar(seat)->p-game.player.p)) : std::string(blocked);
        c.friendMark(at+V2{10,21},seat);
        menuRow(c,at+V2{26,0},{width-26,42},room.name(seat),seat==game.selection,value,false,seat,Action::Teleport);
        c.describe(Room::plain(seat),blocked.empty() ? "" : "Unavailable").off=!blocked.empty();
        at.y+=pitch;
    }
    menuFooter(c,game,origin+V2{20,size.y-58},width,"Teleport",game.travelBlock(game.selection).empty());
    auto& confirm=c.buttons[c.buttons.size()-2];
    confirm.index=game.selection;
    confirm.label.clear(); // A tap on a friend chooses them directly.
    if (game.noticeTime>0) menuNotice(c,game,origin,size);
}

constexpr std::string_view AppIconLabel="App icon";
constexpr std::string_view AppIconNames[]{"Helix","Crown Gallery","Bay Lights","Bridge Gold",
                                          "Starting Grid","Sounding Bridge","Skyport"};
static_assert(std::size(AppIconNames)==AppIconNumbers.size());

std::string appIconTitle(int index) {
    return std::to_string(AppIconNumbers[index])+"  "+std::string(AppIconNames[index]);
}

void appIconMenu(Canvas& c,const Game& game) {
    constexpr float inset=20, header=52, gap=10;
    constexpr int count=int(AppIconNumbers.size()), rows=(count+AppIconColumns-1)/AppIconColumns;
    const float width=std::min(c.width-32,808.f)-2*inset;
    const float side=(width-gap*(AppIconColumns-1))/AppIconColumns;
    const V2 tile{side,side+46};
    const float footer=header+rows*tile.y+(rows-1)*gap+16;
    const V2 size{width+2*inset,footer+38+2*inset};
    const V2 origin=(V2{c.width,c.height}-size)*.5f, p=origin+V2{inset,inset};
    c.glass(origin,size,21,.68f);
    menuTitle(c,p,AppIconLabel);
    c.text(p+V2{width,12},(game.gamepad ? "D-pad" : directions(game))+"   Browse",16,Silver,Align::Right);
    for (int i=0;i<count;++i) {
        const int row=i/AppIconColumns, columns=std::min(AppIconColumns,count-row*AppIconColumns);
        const float column=i%AppIconColumns+.5f*(AppIconColumns-columns);
        const V2 at=p+V2{column*(side+gap),header+row*(tile.y+gap)};
        const int number=AppIconNumbers[i];
        const bool focus=i==game.selection, current=number==game.appIcon;
        const auto status=current ? "Current" : i==0 ? "Default" : "";
        c.button(at,tile,Action::Select,i,focus);
        c.describe(appIconTitle(i),status);
        if (focus) c.rect(at,tile,Paper,.92f,11);
        c.text(at+V2{12,8},std::to_string(number),18,focus ? Ink : Silver,Align::Left,1,Typeface::Display);
        c.text(at+V2{side-12,9},status,16,focus ? Ink : current ? Cyan : Silver,Align::Right,1,Typeface::Emphasis);
        c.items.push_back({Glyph::AppIcon,at+V2{0,20},{side,side},{},RGB(number),1,0,{}});
        c.text(at+V2{side*.5f,tile.y-31},AppIconNames[i],18,focus ? Ink : Paper,Align::Center,1,Typeface::Emphasis);
    }
    menuFooter(c,game,p+V2{0,footer},width,"Select");
    c.buttons[c.buttons.size()-2].label.clear(); // On the phone a tap selects the icon directly.
    menuNotice(c,game,origin,size);
}

void pauseMenu(Canvas& c, const Game& game) {
    constexpr std::string_view options[]{"Resume", "Garage", "City atlas", "Graphics", "Instruments",
                                         "Time & weather", "Repair vehicle", "Handling", "Controls", "Phone controller", "Traffic", "Race", "Chase", "Play together", "Update available", "Quit"};
    static_assert(std::size(options)==PauseRows);
    const int lastGroup = game.settingsRow(UpdateRow) ? UpdateRow : PauseRows-1;
    constexpr float inset = 20, header = 50, groupGap = 10;
    const bool event = game.eventSelection>=0;
    const auto visible=game.pauseRows();
    const std::string convergence=std::to_string(game.convergence)+" m";
    const auto targets=game.showQuickTP() ? game.teleportTargets() : std::uint8_t{};
    const float row = std::min(40.f,440.f/visible.size()); // Every row more keeps the panel's height, with room for a notice below.
    float rows = 0;
    for (int i:visible) rows += row + ((i==3 || i==lastGroup) ? groupGap : 0.f);
    const float footer = header + rows + 32;
    const V2 size{std::min(c.width-32,event ? 434.f : 808.f), 2*inset+footer+38};
    const V2 origin = (V2{c.width,c.height}-size)*.5f;
    const V2 p = origin+V2{inset,inset};
    const float gap = size.x*.05f;
    const float width = event ? size.x-2*inset : (size.x-2*inset-gap)*.5f+20;
    const float controls = p.x+width+gap;
    const float edge = origin.x+size.x-inset;
    c.glass(origin, size, 21, .68f);
    if (!event) c.rect(p+V2{width+gap*.5f,0}, {1,size.y-2*inset}, Paper, .14f);
    menuTitle(c, p+V2{13,0}, event ? "Settings" : game.room.together() ? "Menu" : "Paused");
    const auto time = timeLabel(game);
    const int people = std::popcount(game.room.members);
    const std::string players = std::to_string(people)+(people==1 ? " player" : " players");
    float y = p.y+header;
    for (int i:visible) {
        if (i==QuickTPRow) {
            quickTPRow(c,game,{p.x,y},{width,row},targets);
            y+=row;
            continue;
        }
        if (i==AppIconRow) {
            menuRow(c,{p.x,y},{width,row},AppIconLabel,game.selection==i,appIconTitle(game.appIconIndex()),false,i);
            y+=row;
            continue;
        }
        if (i == 3 || i == lastGroup) y += groupGap;
        std::string_view value, key;
        if (i == 3) value = game.quality == Quality::Core ? "Core   30 FPS" : "High   60 FPS";
        if (i == 4) value = game.hud ? "On" : "Off";
        if (i == 5) value = time;
        if (i == 6 && game.mode()==Mode::Road) {
            const Damage& d = game.player.damage;
            float depth=0;
            for (const auto& dent:d.dents) depth=std::max(depth,dent.depth);
            const bool flat=std::any_of(d.wheel.begin(),d.wheel.end(),[](float wear){return wear>=.90f;});
            value=d.onFire() ? "On fire" : d.stalled() ? "Stalled" : flat ? "Flat tire" :
                  d.powerLoss>=.30f ? "Power loss" : d.detached() ? "Hood lost" :
                  depth>.15f ? "Crushed" : depth>.015f ? "Dented" : d.worn>=.3f ? "Worn tires" : d.revision ? "Scuffed" : "Intact";
        }
        const bool sight=i==7 && game.pilot.active;
        if (i == 7) value = sight ? std::string_view(convergence) : "Sensitivity";
        if (i == RaceRow) key = game.key(Action::EnterRace,Keys::Road);
        if (i == ChaseRow) key = game.key(Action::EnterChase,Keys::Road);
        if (i == TogetherRow) value = game.room.together() ? std::string_view(players) : game.room.opening() ? "Connecting" : "";
        if (i == TogetherRow) key = game.key(Action::PlayTogether);
        if (i == TrafficRow) value = Game::densities[int(game.trafficSetting())];
        if (i == PhoneRow) value = game.phone.phase==Phone::Paired ? "Connected" : game.gamepad ? "Pair" : "";
        if (i == PhoneRow) key = game.key(Action::PairPhone);
        const bool back = event && !i;
        const auto craft=game.pilot.plane.craft;
        const auto leave=!game.pilot.active ? "Leave boat" : skyport::drone(craft) ? "Leave drone" :
                         skyport::helicopter(craft) ? "Leave helicopter" : "Leave plane";
        const auto title=sight ? "Gun convergence" : i==6 && game.mode()!=Mode::Road ? leave : options[i];
        menuRow(c, {p.x,y}, {width,row}, back ? "Back" : title, game.selection == i, value, false, i,
                back ? Action::Back : Action::Select, key);
        c.buttons.back().main = !event && !i;
        if (i == PhoneRow) c.buttons.back().label.clear(); // A phone that shows this menu is connected.
        if (i == 3 || i == 4 || i == TrafficRow || sight)
            for (const Action way : {Action::Left,Action::Right}) c.offer(way,i,title,value);
        y += row;
    }
    adjustmentHints(c, game, {p.x,y+10}, width);
    menuFooter(c,game,p+V2{0,footer},width,"Select",game.selection!=QuickTPRow || targets);
    c.buttons[c.buttons.size()-2].label.clear(); // A thumb chooses with its first touch.
    menuNotice(c, game, origin, size);

    if (event) return;
    const bool pad = game.gamepad;
    const auto key = [&](Action command, std::string_view other = "Pause menu") {
        const auto name = game.key(command,Keys::Road);
        return std::string(name.empty() ? other : name);
    };
    const auto gas = key(Action::Prev), brake = key(Action::Next);
    const auto photo = key(Action::Photo,key(Action::Pause)+" + "+std::string(game.key(Action::Photo,Keys::Menu)));
    using Binding=std::pair<std::string_view,std::string>;
    const Binding road[]{
        {"Drive / brake",gas+" / "+brake}, {"Steer",pad ? "Left stick" : key(Action::Left)+" / "+key(Action::Right)},
        {"Handbrake",key(Action::Handbrake)}, {"Nitro","Hold "+key(Action::Nitro)},
        {"Reverse","Brake and keep holding "+brake}, {"Camera",key(Action::Camera)},
        {"Look around",pad ? "Right stick" : "Mouse"}, {"Rear view","Hold "+key(Action::LookBack)},
        {"Photo / capture",photo+" / "+std::string(game.key(Action::Confirm))}, {"Garage",key(Action::Garage)},
        {"City atlas",key(Action::Atlas)}, {"Routes",key(Action::Routes,"Set in city atlas")}, {"Instruments",key(Action::Hud)},
        {"Music bar",key(Action::MusicBar)},
        {"Friend arrows",key(Action::FriendArrows,"Play together menu")},
        {"Time & weather",key(Action::Time)}, {"Repair",key(Action::Repair)}, {"Recover",key(Action::Reset)+"  1 s"}
    };
    const auto padKey=[&](std::string_view name){return std::string(Keys::name(name,game.playstation));};
    const bool phone=!game.filtered.stick && game.filtered.tilt && game.phone.phase==Phone::Paired;
    const auto flightKey=[&](std::string input,std::string_view onRadio,std::string_view onPhone) {
        if (game.filtered.stick) return std::string(onRadio);
        if (phone) return std::string(onPhone);
        return input;
    };
    const bool atHangar=game.pilot.active && game.nearbyGarage()==HangarPad, atDock=game.skipper.active && game.nearbyGarage()==DockPad;
    const bool jumping=game.jumping();
    const bool rotor=game.pilot.active && skyport::rotorcraft(game.pilot.plane.craft);
    const bool drone=rotor && skyport::drone(game.pilot.plane.craft);
    const auto pitchKeys=jumping ? gas+" / "+brake+" after takeoff" : key(Action::Nitro)+" / "+key(Action::Handbrake);
    const Binding flight[]{
        {"Taxi / back up",flightKey(pad ? gas+" / "+brake : key(Action::Nitro)+" / "+key(Action::Handbrake),"Left stick up / "+flightRadioBrake(game),"Gas / Brake")},
        {"Takeoff / thrust",flightKey("Hold "+gas,"Left stick up / down","Nose up / Gas")},
        {drone ? "Flip / barrel roll" : "Afterburner",drone ?
            flightKey(pad ? padKey("Gamepad_FaceButton_Bottom")+" + left stick" : "V + W / S / A / D",
                      game.transmitter.automatic ? "SD + right stick" : "Nitro + right stick","V + direction on keyboard") :
            flightKey(pad ? "Hold "+padKey("Gamepad_FaceButton_Bottom") : "Hold V",game.transmitter.automatic ? "SD" : "Nitro switch","V on keyboard")},
        {rotor ? "Rise / descend" : "Airbrake",rotor ? flightKey(gas+" / "+brake,"Left stick up / down","Gas / Brake") :
                                                      flightKey(brake,flightRadioBrake(game),"Brake")},
        {"Fire","Hold "+(rotor && game.filtered.stick && game.transmitter.flightBrake() ? flightRadioBrake(game) :
                         pad ? padKey(Keys::FireButton) : std::string(Keys::FireKey))},
        {rotor || jumping ? "Roll" : "Steer / roll",flightKey(pad ? "Left stick left / right" : key(Action::Left)+" / "+key(Action::Right),
                                  "Right stick left / right","Tilt or slide")},
        {rotor ? "Forward / back" : "Pitch up / down",
            flightKey(pad ? (rotor ? "Left stick forward / back" : "Left stick back / forward") : pitchKeys,
                      rotor ? "Right stick forward / back" : "Right stick back / forward",rotor ? "Nose down / Nose up" : "Nose up / Nose down")},
        {"Yaw",flightKey(pad ? padKey("Gamepad_LeftShoulder")+" / "+padKey("Gamepad_RightShoulder") : "Q / E",
                         "Left stick left / right","Q / E on keyboard")},
        {"Camera",phone ? "View" : key(Action::Camera)},{"Look around",pad ? "Right stick" : "Mouse"},
        {"Rear view",phone ? "Hold View" : "Hold "+key(Action::LookBack)},
        {"Photo / capture",photo+" / "+std::string(game.key(Action::Confirm))},
        {jumping ? "Find a garage" : atHangar ? "Garage" : "Find Hangar 3",atHangar ? garageTap(game) : key(Action::Garage)},
        {"City atlas",key(Action::Atlas)},{"Instruments",key(Action::Hud)},{"Music bar",key(Action::MusicBar)},
        {"Time & weather",key(Action::Time)},
        {jumping ? "Recover" : rotor ? "Return to pad" : "Back to the runway",
            phone ? (jumping ? "Hold Repair" : "Hold to reset") : key(Action::Reset)+"  1 s"}
    };
    const Binding water[]{
        {"Ahead / astern",flightKey(gas+" / "+brake,"Left stick up / down","Gas / Brake")},
        {"Steer",flightKey(pad ? "Left stick" : key(Action::Left)+" / "+key(Action::Right),"Right stick left / right","Tilt or slide")},
        {"Bow up / down",flightKey(pad ? "Left stick back / forward" : "E / X","Right stick back / forward","E / X on keyboard")},
        {"Slide",flightKey(key(Action::Handbrake),game.transmitter.automatic ? "SE" : "Handbrake switch","Slide")},
        {"Nitro",flightKey("Hold "+key(Action::Nitro),game.transmitter.automatic ? "SD" : "Nitro switch","Hold Nitro")},
        {"Camera",phone ? "View" : key(Action::Camera)}, {"Look around",pad ? "Right stick" : "Mouse"},
        {"Rear view",flightKey("Hold "+key(Action::LookBack),game.transmitter.automatic ? "Channel 7" : "Rear view switch","Hold View")},
        {"Photo / capture",photo+" / "+std::string(game.key(Action::Confirm))},
        {atDock ? "Garage" : "Find the dock",atDock ? garageTap(game) : key(Action::Garage)},
        {"City atlas",key(Action::Atlas)}, {"Instruments",key(Action::Hud)}, {"Music bar",key(Action::MusicBar)},
        {"Time & weather",key(Action::Time)}, {"Repair",key(Action::Repair)}, {"Back to clear water",phone ? "Hold to reset" : key(Action::Reset)+"  1 s"}
    };
    const auto air=std::span<const Binding>(flight).subspan(jumping ? 5 : drone ? 2 : rotor ? 3 : 0);
    const auto bindings=jumping || game.pilot.active ? air : game.skipper.active ? std::span<const Binding>(water) : std::span<const Binding>(road);
    const auto heading=jumping ? "In the air" : game.pilot.active ? "While flying" : game.skipper.active ? "On the water" : "While driving";
    c.text({controls,p.y+8},heading,22,Paper,Align::Left,1,Typeface::Emphasis);
    const int firstGap=jumping ? 3 : game.pilot.active ? 7 : 5;
    const float step = (footer+19-header-row*.5f-2*groupGap)/(std::size(bindings)-1);
    y = p.y+header+row*.5f;
    for (int i = 0; i < int(std::size(bindings)); ++i) {
        if (i==firstGap || i==firstGap+4) y+=groupGap;
        const auto& [action,input] = bindings[i];
        const float height = std::clamp((edge-controls-14)/(textWidth(action,1)+textWidth(input,1)),14.f,17.f);
        const float top = y-height*.54f;
        c.text({controls,top}, action, height, Silver);
        c.text({edge,top}, input, height, Paper, Align::Right, 1, Typeface::Emphasis);
        y += step;
    }
}

constexpr V2 HandlingSize{542,620};

void handlingMenu(Canvas& c, const Game& game) {
    constexpr float width = HandlingSize.x-44, side = 56, gap = 7, middle = width-2*(side+gap);
    const V2 origin = (V2{c.width,c.height}-HandlingSize)*.5f;
    const V2 p = origin+V2{22,22};
    c.glass(origin, HandlingSize, 22, .64f);
    menuTitle(c, p, "Handling");
    for (int i=0; i<Handling::Count; ++i) {
        const bool focus = game.selection == i;
        const auto label = Handling::ranges[i].label;
        const int value = game.handling.at(i);
        const std::string percent = std::to_string(value)+"%";
        const V2 row = p+V2{0,50.f+63*i};
        const V2 center = row+V2{side+gap,0};
        c.button(row, {side,56}, Action::Left, i);
        c.describe(label,percent).off = value==Handling::Min;
        c.button(center, {middle,56}, Action::Select, i, focus);
        c.button(row+V2{width-side,0}, {side,56}, Action::Right, i);
        c.describe(label,percent).off = value==Handling::Max;
        c.text(row+V2{side*.5f,12}, "-", 28, Paper, Align::Center, value==Handling::Min ? .35f : 1.f);
        c.text(row+V2{width-side*.5f,12}, "+", 28, Paper, Align::Center, value==Handling::Max ? .35f : 1.f);
        c.text(center+V2{16,6}, label, 19, Paper);
        c.text(center+V2{middle-16,6}, percent, 19, focus ? Cyan : Silver, Align::Right);
        const V2 track = center+V2{18,38};
        constexpr float span = middle-36;
        const float fill = span*value/Handling::Max;
        c.rect(track, {span,4}, Paper, .22f, 2);
        if (fill>0) c.rect(track, {fill,4}, focus ? Cyan : SeaGlass, 1, 2);
        c.rect(track+V2{span*.5f-1,-3}, {2,10}, Paper, .7f, 1);
        c.rect(track+V2{fill-6,-4}, {12,12}, Paper, 1, 6);
        c.buttons.push_back({track-V2{6,12},{span+12,28},Action::Adjust,i});
        c.describe(label,std::to_string(float(value)/Handling::Max));
    }
    adjustmentHints(c, game, p+V2{0,498}, width);
    constexpr float split = 280;
    menuRow(c, p+V2{0,530}, {split,46}, "Reset defaults", game.selection == Handling::Count, {}, false, Handling::Count,
            Action::Select, game.selection == Handling::Count ? game.key(Action::Confirm) : "");
    menuRow(c, p+V2{split+gap,530}, {width-split-gap,46}, "Back", game.selection == Handling::Count+1, {}, false, Handling::Count+1,
            Action::Back, game.key(Action::Back));
    if (game.room.together()) menuNotice(c,game,origin,HandlingSize);
}

constexpr V2 TransmitterSize{542,212+44*Transmitter::Count};

void transmitterMenu(Canvas& c, const Game& game) {
    constexpr float width = TransmitterSize.x-44, row = 44, gap = 7, split = 280;
    const Transmitter& radio = game.transmitter;
    const V2 origin = (V2{c.width,c.height}-TransmitterSize)*.5f;
    const V2 p = origin+V2{22,22};
    c.glass(origin, TransmitterSize, 22, .64f);
    c.title = "Transmitter"; // Its own name may hold one of a person and stays on the Mac.
    c.text(p+V2{0,3}, radio.name, std::min(32.f,width/std::max(1.f,textWidth(radio.name,1,Typeface::Display))), Paper,
           Align::Left, 1, Typeface::Display);
    // Everything it sends, as it moves.
    const int switches = int(radio.now.size())-radio.axes, columns = std::max(1,(switches+1)/2);
    const float pitch = std::min(28.f,(width-15.f*columns-20)/std::max(1,radio.axes));
    for (int i=0; i<radio.axes; ++i) {
        const V2 at = p+V2{6+pitch*i,60};
        c.rect(at-V2{2,0}, {4,40}, Paper, .22f, 2);
        c.rect(at+V2{-6,34-40*radio.now[i]}, {12,12}, Paper, 1, 6);
    }
    for (int i=0; i<switches; ++i)
        c.rect(p+V2{width-15.f*(columns-i%columns)+5,66.f+18*(i/columns)}, {10,10}, radio.now[radio.axes+i]>.5f ? Cyan : Paper,
               radio.now[radio.axes+i]>.5f ? 1.f : .22f, 3);
    for (int i=0; i<Transmitter::Count; ++i) {
        const bool learning = radio.learning==i, focus = radio.learning<0 ? game.selection==i : learning;
        const int input = radio.layout[i].index;
        const std::string value = learning ? i==Transmitter::Steering ? "Full right, full left, let go" :
                i==Transmitter::Gas || i==Transmitter::Brake ? "All the way, then back" : "Flip a switch" :
            input<0 ? "None" : (input<radio.axes ? "Axis " : "Switch ")+std::to_string(input<radio.axes ? input+1 : input-radio.axes+1);
        const V2 at = p+V2{0,118+row*i};
        menuRow(c, at, {width,row}, Transmitter::names[i], focus, value, false, i);
        if (learning || input<0) continue;
        constexpr float from = 170, span = 200;
        const float amount = radio.amount(i), zero = i==Transmitter::Steering ? span*.5f : 0;
        const float to = zero+amount*(span-zero);
        const RGB ink = focus ? Ink : Paper;
        const V2 track = at+V2{from,row*.5f-2};
        c.rect(track, {span,4}, ink, .22f, 2);
        if (amount!=0) c.rect(track+V2{std::min(zero,to),0}, {std::abs(to-zero),4}, focus ? Ink : Cyan, 1, 2);
        c.rect(track+V2{to-6,-4}, {12,12}, ink, 1, 6);
    }
    const V2 foot = p+V2{0,TransmitterSize.y-90};
    const bool busy = radio.learning>=0;
    // Choosing a row ends the setup, so these two are none while it runs.
    menuRow(c, foot, {split,46}, busy ? "Skip" : "Set up", !busy && game.selection==Transmitter::Count,
            {}, false, busy ? -1 : Transmitter::Count, busy ? Action::Confirm : Action::Select,
            busy || game.selection==Transmitter::Count ? game.key(Action::Confirm) : "");
    menuRow(c, foot+V2{split+gap,0}, {width-split-gap,46}, busy ? "Cancel" : "Back", !busy && game.selection==Transmitter::Count+1,
            {}, false, busy ? -1 : Transmitter::Count+1, Action::Back, game.key(Action::Pause));
    if (game.room.together()) menuNotice(c,game,origin,TransmitterSize);
}

void controlsMenu(Canvas& c, const Game& game) {
    constexpr float inset=22, header=52, line=27, button=42;
    const float bottom=game.controlsRow(Keys::BackRow)->y*line;
    const V2 size{std::min(c.width-32,860.f),2*inset+header+bottom+button};
    const V2 origin=(V2{c.width,c.height}-size)*.5f, p=origin+V2{inset,inset};
    const float gap=.03f*size.x, width=(size.x-2*inset-2*gap)/3;
    const auto device=game.gamepad ? Keys::Gamepad : Keys::Keyboard;
    c.glass(origin,size,22,.68f);
    menuTitle(c,p+V2{13,0},"Controls");
    for (int row=0,group=-1;row<Keys::Rows;++row) {
        const auto at=game.controlsRow(row);
        if (!at) continue;
        const V2 corner=p+V2{at->x*(width+gap),header+at->y*line};
        const bool focus=game.selection==row;
        if (row==Keys::ResetRow) {
            menuRow(c,corner,{width,button},"Reset defaults",focus,{},false,row,Action::Select,focus ? game.key(Action::Confirm) : "");
        } else if (row==Keys::VibrationRow) {
            const auto value=std::to_string(game.vibration.strength)+"%";
            menuRow(c,corner,{width,line},"Vibration",focus,value,false,row);
            for (const Action way:{Action::Left,Action::Right}) c.offer(way,row,"Vibration",value);
        } else if (row==Keys::TransmitterRow) {
            menuRow(c,corner,{width,line},"Transmitter",focus,{},false,row);
        } else if (row==Keys::BackRow) {
            menuRow(c,corner,{width,button},game.binding ? "Cancel" : "Back",focus,{},false,game.binding ? -1 : row,Action::Back,game.key(Action::Pause));
        } else {
            const auto& action=Keys::rows()[row];
            if (action.group!=group) c.text(corner+V2{13,-line+7},Keys::groups[action.group],17,Silver,Align::Left,1,Typeface::Emphasis);
            group=action.group;
            const auto key=game.keys.now[device][row];
            menuRow(c,corner,{width,line},action.label,focus,focus && game.binding ? device==Keys::Gamepad ? "Press a button" : "Press a key" : Keys::name(key,game.playstation),
                    key!=action.standard[device].key,row);
        }
    }
    menuNotice(c,game,origin,size);
}

void timeMenu(Canvas& c, const Game& game) {
    const bool weather = game.weatherMenu;
    const bool fixed = weather ? game.weather.fixed : game.timeFixed;
    constexpr float width = 396, inset = 22;
    constexpr V2 size{width+2*inset,246+2*inset};
    const V2 origin{std::min(c.width*.05f,48.f),c.height-size.y-(game.room.together() ? 50 : 36)}; // With room for the notice.
    c.glass(origin, size, 21, .68f);
    const V2 p = origin+V2{inset,inset};
    menuTitle(c, p, weather ? "Weather" : "Time of day");
    menuAction(c, p+V2{width-144,0}, {144,40}, Action::Weather, weather ? "Time" : "Weather", game.key(Action::Weather));

    constexpr float center = 88;
    const std::string_view status = fixed ? "Fixed" : weather ? "Changing" : "Running";
    const auto value = weather ? std::string(game.weather.name()) : timeLabel(game);
    const float room = width-textWidth("Changing",18)-20;
    const float height = std::min(weather ? 62.f : 88.f,room/textWidth(value,1));
    c.text(p+V2{0,center-height*.54f}, value, height, Paper, Align::Left, 1, Typeface::Display);
    c.text(p+V2{width,center-10}, status, 18, fixed ? Silver : Cyan, Align::Right, 1, Typeface::Emphasis);

    // Keep the two pairs distinct and the switch and footer stationary across modes.
    constexpr float pair = (width-16)*.5f, step = (pair-6)*.5f;
    const float span = weather ? pair : step;
    float hint = 15;
    for (const Action way : {Action::Prev,Action::Next,Action::Left,Action::Right}) hint = std::min(hint,(span-12)/textWidth(game.key(way),1));
    auto adjust = [&](float x, Action action, std::string_view label, std::string_view key) {
        const V2 at = p+V2{x,136};
        c.button(at, {span,56}, action);
        // The slider of a phone needs no other name than the time it stands for.
        if (action==Action::Left || action==Action::Right) weather ? c.describe(c.title,value) : c.describe(value);
        c.text(at+V2{span*.5f,6}, label, 20, Paper, Align::Center, 1, Typeface::Emphasis);
        c.text(at+V2{span*.5f,39-hint*.54f}, key, hint, Silver, Align::Center);
    };
    if (weather) {
        adjust(0, Action::Left, "Previous", game.key(Action::Left));
        adjust(width-pair, Action::Right, "Next", game.key(Action::Right));
    } else {
        adjust(0, Action::Left, "-1 hour", game.key(Action::Left));
        adjust(pair-step, Action::Right, "+1 hour", game.key(Action::Right));
        adjust(width-pair, Action::Next, "-5 min", game.key(Action::Next));
        adjust(width-step, Action::Prev, "+5 min", game.key(Action::Prev));
        c.offer(Action::Adjust,-1,value,std::to_string(game.minuteOfDay()/1435.f));
    }
    menuFooter(c, game, p+V2{0,208}, width, fixed ? "Resume" : "Freeze");
    if (game.room.together()) menuNotice(c,game,origin,size);
}

// Menu previews must not disturb an existing route until the driver confirms.
const Route& preview(const Game& game, const Destination& stop) {
    static thread_local std::weak_ptr<const City> owner;
    static thread_local V3 from, to;
    static thread_local float yaw = 0, speed = 0;
    static thread_local Route route;
    const Vehicle& v = game.player;
    const float approachYaw = heading(v.travelHeading());
    const float approachSpeed = len(v.velocity.xy());
    const float slack = stop.seat<0 ? 0.f : 15.f; // A friend on the move does not need a search in every picture.
    if (owner.lock() != game.city || len2(to-stop.p)>slack*slack || len2(from-v.p)>0 ||
        yaw != approachYaw || speed != approachSpeed) {
        owner = game.city;
        from = v.p;
        to = stop.p;
        yaw = approachYaw;
        speed = approachSpeed;
        route = routeTo(*game.city,from,yaw,to,speed);
        if (const auto lane = quayLane(stop); !lane.empty()) {
            Navigation way;
            way.pin = stop;
            way.choose(Navigation::Custom,*game.city,v);
            if (way.route.roads.empty() && !way.route.line.empty()) route = way.route; // Already on the quay.
            else if (!route.line.empty()) for (const V2 p : lane) {
                route.distance += len(p-route.line.back().xy());
                route.line.push_back({p,stop.p.z});
            }
        }
    }
    return route;
}

Chart atlasChart(Canvas& c,const Game& game,V2 origin,V2 size) {
    V2 lo = game.player.p.xy(), hi = lo;
    auto include = [&](V2 p) {
        lo = {std::min(lo.x,p.x),std::min(lo.y,p.y)};
        hi = {std::max(hi.x,p.x),std::max(hi.y,p.y)};
    };
    for (const Road& road : game.city->roads)
        for (V3 point : road.path) include(point.xy());
    const float overview = std::min((size.x-46)/std::max(1.f,hi.x-lo.x),(size.y-48)/std::max(1.f,hi.y-lo.y));
    c.mapCenter = game.mapMoved ? game.mapCenter : (hi+lo)*.5f;
    c.mapZoom = game.mapZoom;
    c.mapOrigin = origin;
    c.mapSize = size;
    c.mapScale = overview*c.mapZoom;
    return {origin,size,c.mapCenter,{c.mapScale,0}};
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
    const float x = std::abs(d.x), y = std::abs(d.y);
    return std::abs(offset.x) < half.x+x+item.size && std::abs(offset.y) < half.y+y+item.size &&
           std::abs(cross(offset,d)) < half.x*y+half.y*x+item.size*len(d);
}

constexpr RGB AtlasYellow = 0xffdb55;

// The lane a click would pick. The search only runs again once the pointer or the view moves.
const Spawn& laneUnder(const Game& game, V2 world) {
    static thread_local std::weak_ptr<const City> owner;
    static thread_local V2 from;
    static thread_local Spawn lane;
    if (owner.lock() != game.city || len2(from-world)>0) {
        owner = game.city;
        from = world;
        lane = game.waypoint(world);
    }
    return lane;
}

// An open ring moves freely with the cursor and leaves the street inside it in
// view. A leader ties it to the dot on the lane it will use.
void atlasPin(Canvas& c, const Chart& map, V2 cursor, V2 lane, std::string_view name, RGB color) {
    if (len2(cursor-lane)>12*12) {
        const V2 edge = cursor+unit(lane-cursor)*10;
        map.segment(c,edge,lane,3.5f,Ink);
        map.segment(c,edge,lane,1.5f,color);
    }
    if (map.contains(lane,4)) {
        c.rect(lane-V2{4,4},{8,8},Ink,1,4);
        c.rect(lane-V2{2.5f,2.5f},{5,5},color,1,2.5f);
    }
    if (!map.contains(cursor,0)) return;
    constexpr int sides = 24;
    for (float weight : {5.f,2.25f})
        for (int i=0; i<sides; ++i)
            c.line(cursor+dir(Tau*i/sides)*9,cursor+dir(Tau*(i+1)/sides)*9,weight,weight>3 ? Ink : color);
    if (name.empty()) return;
    const float half = textWidth(name,17,Typeface::Emphasis)*.5f+8;
    const float y = cursor.y-map.origin.y<46 ? cursor.y+16 : cursor.y-41;
    const float x = clamp(cursor.x,map.origin.x+half+4,map.origin.x+map.size.x-half-4);
    c.rect({x-half,y},{2*half,25},Ink,.92f,5);
    c.text({x,y+4},name,17,color,Align::Center,1,Typeface::Emphasis);
}

std::string_view atlasEventName(const Game& game,const Canvas::Button& event) {
    if (event.action==Action::MapFriend) return game.room.name(event.index);
    if (event.action==Action::MapGarage) return GaragePads[event.index].name;
    if (event.action==Action::MapPark) return StuntParks[event.index].name;
    if (event.action==Action::MapRace) return game.mapCourses()[event.index].name;
    return Jumps[event.index].name;
}

bool atlasEventMatches(const Game& game,const Canvas::Button& event,const Destination& pin) {
    if (event.action==Action::MapFriend) return event.index==pin.seat;
    return pin.seat<0 && atlasEventName(game,event)==pin.name;
}

std::vector<Canvas::Button> atlasLaunches(Canvas& c,const Chart& map,const Game& game,V2 player) {
    constexpr V2 half{12,12};
    std::vector<Canvas::Button> events;
    const auto courses=game.mapCourses();
    events.reserve(Jumps.size()+StuntParks.size()+courses.size()+GaragePads.size());
    std::array<V2,ZoneNames.size()> districts;
    for (std::size_t i=0; i<districts.size(); ++i) districts[i] = map.project(destinations()[i].p.xy());

    // Only the artwork moves. Clicks retain the original jump or pad index.
    auto available = [&](V2 at) {
        if (!map.contains(at,13)) return false;
        if (at.y>map.origin.y+map.size.y-50 && at.x<map.origin.x+212) return false;
        auto overlaps = [&](V2 other,float gap) {
            return std::abs(at.x-other.x)<gap && std::abs(at.y-other.y)<gap;
        };
        if (overlaps(player,28)) return false;
        for (V2 dot : districts) if (overlaps(dot,26)) return false;
        for (const auto& event : events) if (overlaps(event.p+half,25)) return false;
        return true;
    };
    auto place = [&](V2 world,Action action,int index) {
        const V2 anchor = map.project(world);
        if (!map.contains(anchor,0)) return;
        V2 at = anchor;
        if (!available(at)) {
            static const auto rays = [] {
                std::array<V2,16> offsets;
                for (std::size_t i=0; i<offsets.size(); ++i) offsets[i] = dir(Tau*i/offsets.size());
                return offsets;
            }();
            bool found = false;
            for (float radius=1; radius<=96 && !found; ++radius) {
                for (V2 ray : rays) {
                    at = anchor+ray*radius;
                    if (available(at)) { found = true; break; }
                }
            }
            if (!found) return;
            const bool flag = action==Action::MapRace;
            if (len2(at-anchor)>(flag ? 9*9 : 13*13)) {
                map.segment(c,anchor,at,3,Ink);
                map.segment(c,anchor,at,1.25f,flag ? AtlasYellow : action==Action::MapGarage ? Silver : JumpOrange,flag ? 1.f : .55f);
            }
        }
        events.push_back({at-half,half*2,action,index});
    };
    if (game.mode()==Mode::Road) {
        for (int i=0; i<int(StuntParks.size()); ++i) place(StuntParks[i].marker(),Action::MapPark,i);
        for (int i=0; i<int(Jumps.size()); ++i) place(Jumps[i].marker(),Action::MapJump,i);
    }
    for (int i=0; i<int(courses.size()); ++i) place(courses[i].pad.p.xy(),Action::MapRace,i);
    for (int i=0; i<int(GaragePads.size()); ++i) place(padPlace(game,i),Action::MapGarage,i);

    return events;
}

void atlasSymbols(Canvas& c,const Game& game,std::span<const Canvas::Button> events,const MapMarks& friends,
                  const Canvas::Button* selected) {
    // buttonAt walks backwards. Register these after district dots and captions.
    for (const auto& event : events) {
        const bool flag = event.action==Action::MapRace;
        const bool hover = event.contains(c.pointer);
        const bool routed = game.nav.destination==Navigation::Custom && atlasEventMatches(game,event,game.nav.pin);
        const V2 at = event.p+event.size*.5f;
        // Preserve the full click target independently of the small directional glyph.
        c.buttons.push_back(event);
        const bool ring = hover || &event==selected || routed;
        const RGB stroke = hover && &event!=selected ? Paper : Amber;
        if (event.action==Action::MapFriend) {
            if (ring) c.rect(at-V2{12,12},{24,24},stroke,1,12);
            for (const auto& [seat,mark] : friends) if (seat==event.index) friendMark(c,game,seat,mark);
        } else if (event.action==Action::MapGarage || event.action==Action::MapPark) {
            if (ring) c.rect(at-V2{12,12},{24,24},stroke,1,7);
            c.rect(at-V2{10,10},{20,20},Ink,.95f,5);
            if (event.action==Action::MapPark) parkMark(c,at);
            else padMark(c,at,17.5f,event.index,Silver,Cyan);
        } else if (flag) {
            // Keep the full 24-unit target for both the pointer and controller.
            if (ring) c.rect(at-V2{11,11},{22,22},stroke,1,6);
            c.rect(at-V2{9,9},{18,18},Ink,.95f,4);
            if (game.mapCourses()[event.index].pursuit>0) {
                constexpr RGB chase=0xff896b;
                c.line(at+V2{-5,-5},at+V2{0,0},2,chase);
                c.line(at+V2{0,0},at+V2{-5,5},2,chase);
                c.line(at+V2{1,-5},at+V2{6,0},2,chase);
                c.line(at+V2{6,0},at+V2{1,5},2,chase);
            } else raceFlag(c,at,AtlasYellow,5);
            // The bar below the flag fills up with the levels won there. Eight marks of their own would be thinner than a pixel.
            if (const int won = game.records.beaten(game.mapCourses()[event.index]); won>=0) {
                c.rect(at+V2{-4,3},{11,4},0x4b5662);
                c.rect(at+V2{-4,3},{11.f*float(won+1)/float(Race::levels.size()),4},AtlasYellow);
            }
        } else {
            const V2 forward = Jumps[event.index].direction, side = right(forward)*4;
            if (ring) {
                jumpShape(c,at,forward,1,4,stroke);
                jumpMark(c,at,forward);
            } else c.tri(at+forward*6,at-forward*4+side,at-forward*4-side,JumpOrange,.55f);
        }
    }
}

Typeface streetFace(const Road& road) {
    return road.deck!=Deck::Ground || road.kind==Street::Express ? Typeface::Emphasis : Typeface::Label;
}

V2 streetCaption(const Road& road) {
    return {textWidth(road.name,15,streetFace(road))*.5f+3,10};
}

// The middle of a street's name, seen from the edge of the street.
V2 besideStreet(V2 half, V2 side) {
    const V2 p = side*(3+std::abs(side.y)*half.y);
    // Along a slanted street the near end faces the edge, so a bend cannot leave the name behind.
    return p+(std::abs(side.x)<.1f ? side*(std::abs(side.x)*half.x) : V2{std::copysign(half.x,side.x),0});
}

// Where a street can carry its name: a point on its edge, the side to write on and the smallest map
// scale that keeps the name clear of every line and nearer to its own street than to any other.
struct StreetSpot {
    int road, spread;
    V2 p, side;
    float scale;
};
struct StreetSpots {
    std::weak_ptr<const City> city;
    std::vector<StreetSpot> all;
    std::vector<int> shown; // On the last drawing, so that a name stays put while the map moves.
};

StreetSpots& streetSpots(const std::shared_ptr<const City>& city) {
    static thread_local StreetSpots spots;
    if (spots.city.lock()==city) return spots;
    spots = {city,{},{}};
    const auto& roads = city->roads;
    auto eachCell = [](V2 lo, V2 hi, auto visit) {
        for (int y=cellCoord(lo.y); y<=cellCoord(hi.y); ++y)
            for (int x=cellCoord(lo.x); x<=cellCoord(hi.x); ++x) visit(cellKey(x,y));
    };
    // The straight pieces of every centerline in world meters, listed under the cells they reach.
    struct Piece { V2 a, b; float halfWidth; int road; };
    std::unordered_map<int,std::vector<Piece>> cells;
    const Chart plan{{-1e4f,-1e4f},{2e4f,2e4f},{},{1,0}};
    for (int id=0; id<int(roads.size()); ++id) {
        Canvas lines{};
        plan.path(lines,roads[id].path,1,Ink);
        const V2 reach{roads[id].halfWidth,roads[id].halfWidth};
        for (const Draw& line : lines.items) {
            const V2 lo{std::min(line.a.x,line.b.x),std::min(line.a.y,line.b.y)}, hi = line.a+line.b-lo;
            eachCell(lo-reach,hi+reach,[&](int key) {cells[key].push_back({line.a,line.b,reach.x,id});});
        }
    }
    // Zooming out, a caption grows over the map from its point on the street. This is the first number of
    // meters per pixel at which it touches a line, from the closest zoom on, or the limit.
    constexpr float closest = 1/6.f;
    auto touches = [](const Piece& line, V2 from, V2 center, V2 half, float limit) {
        const V2 d = (line.b-line.a)*.5f, p = line.a+d-from;
        const float x = std::abs(d.x), y = std::abs(d.y);
        float first = closest, last = limit;
        auto axis = [&](float distance, float drift, float growth, float reach) {
            for (float sign : {1.f,-1.f}) {
                const float speed = growth+sign*drift, gap = sign*distance-reach;
                if (speed>0) first = std::max(first,gap/speed);
                else if (gap>=0) return false;
                else if (speed<0) last = std::min(last,gap/speed);
            }
            return first<last;
        };
        return axis(p.x,center.x,half.x,x+line.halfWidth) && axis(p.y,center.y,half.y,y+line.halfWidth) &&
               axis(cross(p,d),cross(center,d),half.x*y+half.y*x,line.halfWidth*len(d)) ? first : limit;
    };
    unsigned index = 0;
    for (int id=0; id<int(roads.size()); ++id) {
        const Road& road = roads[id];
        if (road.kind==Street::Ramp || road.name.empty()) continue;
        const float farthest = road.kind==Street::Local ? 1/.45f : 1/.19f;
        const V2 half = streetCaption(road);
        const int count = std::max(1,int(road.length()/48));
        for (int n=0; n<count; ++n) {
            const float s = road.length()*(n+.5f)/count;
            const V2 at = road.at(s).xy(), normal = right(unit(road.tangent(s).xy()));
            ++index;
            for (V2 side : {normal,-normal}) {
                const V2 edge = at+side*road.halfWidth, middle = besideStreet(half,side);
                const V2 lo{std::min(middle.x-half.x,0.f)-8,std::min(middle.y-half.y,0.f)-8};
                const V2 hi{std::max(middle.x+half.x,0.f)+8,std::max(middle.y+half.y,0.f)+8};
                float reach = farthest;
                eachCell(edge+lo*farthest,edge+hi*farthest,[&](int key) {
                    const auto cell = cells.find(key);
                    if (cell==cells.end()) return;
                    for (const Piece& line : cell->second) {
                        float first = touches(line,edge,(lo+hi)*.5f,(hi-lo)*.5f,reach);
                        if (first<reach) {
                            const V2 a = line.a-at, b = line.b-at;
                            if (roads[line.road].name==road.name) first = touches(line,edge,middle,half-V2{2,3},reach);
                            // Two decks on the very same line can both write beside it.
                            else if (line.halfWidth<=road.halfWidth && dot(a,b)<0 && std::abs(cross(a,b))<.05f*len(b-a))
                                first = touches(line,edge,middle,half+V2{2.5f,2.5f},reach);
                        }
                        reach = first;
                    }
                });
                if (reach>closest) spots.all.push_back({id,std::countr_zero(index),edge,side,1/reach});
            }
        }
    }
    // Far apart first, so the next spot is seldom just as close to the edge of the map as the last one.
    std::stable_sort(spots.all.begin(),spots.all.end(),[](const StreetSpot& a, const StreetSpot& b) {
        return a.spread!=b.spread ? a.spread>b.spread : a.scale<b.scale;
    });
    return spots;
}

std::string_view atlasNames(Canvas& c, const Chart& map, const Game& game, const Destination* stop, V2 player,
                            std::span<const Canvas::Button> events, const Canvas::Button* focus, bool freePin,
                            std::size_t streetStart, std::size_t overlayStart, std::size_t markerStart) {
    std::string_view fallback;
    const auto overlayEnd = c.items.size();
    constexpr std::size_t roadLimit = 12;
    std::vector<std::pair<V2,V2>> placed;
    placed.reserve(destinations().size()+events.size()+3+roadLimit);
    for (const auto& event : events)
        placed.emplace_back(event.p+event.size*.5f,event.size*.5f);
    if (freePin)
        placed.emplace_back(map.project(game.mapCursor),V2{12,12});
    auto clear = [&](V2 center, V2 half, bool allowRoute = false) {
        if (!map.contains(center-half,4) || !map.contains(center+half,4)) return false;
        if (center.y+half.y > map.origin.y+map.size.y-38 && center.x-half.x < map.origin.x+200) return false;
        if (std::abs(center.x-player.x) < half.x+20 && std::abs(center.y-player.y) < half.y+20)
            return false;
        for (const auto& [p,r] : placed)
            if (std::abs(center.x-p.x) < half.x+r.x+4 && std::abs(center.y-p.y) < half.y+r.y+4)
                return false;
        for (auto i=allowRoute ? markerStart : overlayStart; i<overlayEnd; ++i)
            if (crossesCaption(c.items[i],center,half+V2{3,3})) return false;
        return true;
    };

    // Elevated road casings are clipped into triangles. Keep their indices
    // because emitting labels can reallocate the canvas.
    std::vector<std::size_t> decks;
    for (auto i=streetStart; i<overlayStart; ++i)
        if (c.items[i].color==Ink) decks.push_back(i);
    auto coversDeck = [&](V2 center, V2 half) {
        const V2 lo = center-half, hi = center+half;
        for (auto i : decks) {
            const Draw& d = c.items[i];
            if (d.kind!=Glyph::Triangle) {
                if (crossesCaption(d,center,half)) return true;
                continue;
            }
            if (std::max({d.a.x,d.b.x,d.c.x})<lo.x || std::min({d.a.x,d.b.x,d.c.x})>hi.x ||
                std::max({d.a.y,d.b.y,d.c.y})<lo.y || std::min({d.a.y,d.b.y,d.c.y})>hi.y) continue;
            auto outside = [&](V2 a,V2 b,V2 opposite) {
                const V2 axis = right(b-a);
                const float reach = std::abs(axis.x)*half.x+std::abs(axis.y)*half.y;
                const float side = dot(center-a,axis);
                return std::abs(side)>reach && side*dot(opposite-a,axis)<0;
            };
            if (!outside(d.a,d.b,d.c) && !outside(d.b,d.c,d.a) && !outside(d.c,d.a,d.b)) return true;
        }
        return false;
    };

    auto caption = [&](V2 center, std::string_view label, float size, RGB color, Typeface face) {
        const V2 top = center-V2{0,size*.54f};
        for (V2 shift : {V2{-1.5f,0},V2{1.5f,0},V2{0,-1.5f},V2{0,1.5f}})
            c.text(top+shift,label,size,Ink,Align::Center,1,face);
        c.text(top,label,size,color,Align::Center,1,face);
    };

    const auto* hovered = c.buttonAt(c.pointer);
    const int hoveredMarker = hovered && hovered->action==Action::Select ? hovered->index : -1;
    // Reserve the selected caption before laying out the surrounding names.
    auto name = [&](std::string_view label, V2 at, int index, bool selected, RGB plain = Paper) {
        if (!map.contains(at,10)) return;
        const bool compact = index<0 || (index==Navigation::Custom && game.mapLevels.size()>1);
        const float size = selected && !compact ? 21.f : 18.f;
        const auto face = selected && !compact ? Typeface::Display : Typeface::Emphasis;
        const V2 half{textWidth(label,size,face)*.5f+3,selected && !compact ? 13.f : 11.f};
        // The player arrow can occupy the landing ring after fast travel.
        const float gap = selected || len2(at-player)<35*35 ? 21.f : 15.f;
        const float x = (half.x+gap)*(at.x < map.origin.x+map.size.x*.5f ? -1.f : 1.f);
        const float y = (half.y+gap)*(at.y-map.origin.y<half.y*2+gap+4 ? 1.f : -1.f);
        const V2 options[]{{0,y},{0,-y},{x,0},{-x,0},{x*.7f,y},{-x*.7f,y},
                           {x*.7f,-y},{-x*.7f,-y},{x,y},{-x,y},{x,-y},{-x,-y}};
        // Long captions may need to clear the entire highlighted lane.
        const float farY = 2.4f*y;
        const V2 outer[]{{0,farY},{0,-farY},{x*.5f,farY},{-x*.5f,farY},{x*.5f,-farY},{-x*.5f,-farY}};
        V2 center{};
        auto place = [&](std::span<const V2> offsets, bool allowRoute = false) {
            bool found = false;
            for (V2 offset : offsets) {
                V2 candidate = at+offset;
                candidate.x = clamp(candidate.x,map.origin.x+half.x+4,map.origin.x+map.size.x-half.x-4);
                if (!clear(candidate,half,allowRoute)) continue;
                const bool deck = coversDeck(candidate,half);
                if (!found || !deck) center = candidate;
                found = true;
                if (!deck) break;
            }
            return found;
        };
        if (!place(options)) {
            const bool craft = index<0 && !selected;
            if (!selected && !craft) return;
            if (index<0 && !craft) {
                // In a dense cluster the map footer can show the name without hiding another event.
                if (!place(outer)) {
                    fallback = label;
                    return;
                }
            } else if (index==Navigation::Custom) {
                if (!place(outer)) return;
            } else {
                // Icons can crowd the marker, so the name moves up, down or aside past them.
                bool found = place(options,true);
                for (float reach=1.25f; !found && reach<=3.5f; reach+=.25f) {
                    const float r = reach*y;
                    const V2 rows[]{{0,r},{0,-r},{x*.35f,r},{-x*.35f,r},{x*.35f,-r},{-x*.35f,-r},
                                    {x*.7f,r},{-x*.7f,r},{x*.7f,-r},{-x*.7f,-r},{x,r},{-x,r},{x,-r},{-x,-r}};
                    const V2 aside[]{{x*reach,0},{-x*reach,0}};
                    found = (craft && reach<2 && place(aside,true)) || place(rows,true);
                }
                if (!found) return;
            }
        }
        placed.emplace_back(center,half);
        // District names are clickable on the overview. Leave the pavement
        // underneath them available for precise pins at street scale.
        const bool selectable = index>=0 && (!game.movingPin() || game.mapZoom<=1);
        if (selectable) c.buttons.push_back({center-half,half*2,Action::Select,index});
        const bool hover = selectable && (index==hoveredMarker || c.buttons.back().contains(c.pointer));
        const bool friendly = index<0 && selected && focus->action==Action::MapFriend;
        caption(center,label,size,friendly ? Room::colors[focus->index] : selected ? Amber : hover ? Cyan : plain,face);
    };
    if (focus) name(atlasEventName(game,*focus),focus->p+focus->size*.5f,-1,true);
    if (stop) {
        const V2 at = map.project(stop->p.xy());
        if (game.movingPin() && game.mapLevels.size()>1) {
            const std::string label = std::string(stop->name)+"   "+whole(stop->p.z/MetersPerFoot)+" ft";
            name(label,at,game.selection,true);
        } else name(stop->name,at,game.selection,true);
    }
    // Where the planes and boats are goes before the districts.
    for (const auto& event : events)
        if (event.action==Action::MapGarage && Game::craftAt(event.index)!=Mode::Road && (!focus || focus->action!=event.action || focus->index!=event.index))
            name(atlasEventName(game,event),event.p+event.size*.5f,-1,false,Cyan);
    for (int i=0; i<int(destinations().size()); ++i) {
        const auto& district = destinations()[i];
        if (&district!=stop) name(district.name,map.project(district.p.xy()),i,false);
    }

    auto waterName = [&](V2 world, std::string_view label) {
        const V2 center = map.project(world);
        const V2 half{textWidth(label,15)*.5f+2,10};
        if (!clear(center,half) || coversDeck(center,half)) return;
        placed.emplace_back(center,half);
        c.text(center-V2{0,8},label,15,SeaGlass,Align::Center,.78f);
    };
    waterName({0,340},"INLAND BASIN");
    waterName({0,2190},"OUTER HARBOR");
    waterName(bay::Slalom.back().p-V2{10,50},"SLALOM");
    waterName((bay::SpeedTrap[0]+bay::SpeedTrap[1])*.5f-V2{0,46},"SPEED TRAP");
    waterName(bay::Ramps[3].toe+V2{0,60},"RAMPS");
    waterName(bay::Ramps[0].toe+V2{100,-70},"RAMPS");

    // Streets already named keep their spot. Any others take the first free one.
    StreetSpots& spots = streetSpots(game.city);
    const auto& roads = game.city->roads;
    const auto last = std::exchange(spots.shown,{});
    auto street = [&](int id) {
        const StreetSpot& spot = spots.all[id];
        if (spot.scale>map.east.x) return;
        const V2 at = map.project(spot.p);
        if (!map.contains(at,10)) return;
        const Road& road = roads[spot.road];
        if ((stop && road.name==stop->name) || std::any_of(spots.shown.begin(),spots.shown.end(),[&](int other) {
            return roads[spots.all[other].road].name==road.name;
        })) return;
        const V2 half = streetCaption(road), p = at+besideStreet(half,spot.side);
        if (!clear(p,half+V2{10,7})) return;
        placed.emplace_back(p,half);
        spots.shown.push_back(id);
        const auto face = streetFace(road);
        caption(p,road.name,15,face==Typeface::Emphasis ? SeaGlass : Silver,face);
    };
    for (int id : last) street(id);
    for (int id=0; id<int(spots.all.size()) && spots.shown.size()<roadLimit; ++id) street(id);
    return fallback;
}

std::string_view atlasMap(Canvas& c,const Game& game,const Chart& map,V2 extent,const Route* route,const StorySite* story,bool freePin) {
    // The shoreline continues under the controls. Roads, labels and every
    // hit target use only the unobstructed part of the same projection.
    const Chart terrain{map.origin,extent,map.center+(extent-map.size)/(2.f*map.east.x),map.east};
    harbor(c,terrain,*game.city);
    airfield(c,terrain);
    raceway(c,terrain);
    waterfront(c,terrain);
    blocks(c,terrain,*game.city,false);
    const auto streetStart = c.items.size();
    streets(c,map,*game.city,false);
    startLine(c,map);
    const auto overlayStart = c.items.size();
    if (game.mode()!=Mode::Road && game.nav.goal()) {
        map.segment(c,map.project(game.player.p.xy()),map.project(game.nav.goal()->p.xy()),3,Amber);
    } else if (route) {
        const float weight = clamp(4+map.east.x,4,10);
        map.path(c,route->line,weight+4,Ink);
        map.path(c,route->line,weight,Amber);
    }
    const auto markerStart = c.items.size();
    const V2 player = map.project(game.player.p.xy());
    if (game.mapZoom>1.4f) bayMarks(c,map); // Over the whole city they would crowd out the names.
    auto events = atlasLaunches(c,map,game,player);
    const auto friends = mapMarks(map,game,map.origin+map.size*.5f,player);
    for (const auto& [seat,mark] : friends) events.push_back({mark.at-V2{12,12},{24,24},Action::MapFriend,seat});
    const Canvas::Button* selected = nullptr;
    const Canvas::Button* hovered = nullptr;
    for (const auto& event : events) {
        if (game.movingPin() && atlasEventMatches(game,event,game.mapPin)) selected = &event;
        if (event.contains(c.pointer)) hovered = &event;
    }
    const Destination* stop = game.mapGoal();
    if (stop && !map.contains(map.project(stop->p.xy()),14)) stop = nullptr;
    for (int i=0; i<int(destinations().size()); ++i) {
        const auto& district = destinations()[i];
        const V2 at = map.project(district.p.xy());
        if (!map.contains(at,10)) continue;
        const bool selectable=!game.movingPin() || game.mapZoom<=1;
        if (selectable) c.buttons.push_back({at-V2{13,13},{26,26},Action::Select,i});
        if (&district == stop) continue;
        if (selectable && c.buttons.back().contains(c.pointer)) c.rect(at-V2{11,11},{22,22},Cyan,.38f,11);
        marker(c,at,false);
    }

    const auto* pinned = freePin ? stop : nullptr;
    if (freePin) stop=nullptr;
    // At street scale show the GPS entrance as well as the attraction itself.
    const bool distant = stop && selected && (selected->action==Action::MapJump || selected->action==Action::MapPark) &&
                         len2(map.project(stop->p.xy())-selected->p-selected->size*.5f)>24*24;
    if (stop && (!selected || distant)) {
        const V2 at = map.project(stop->p.xy());
        const V2 site = story ? map.project(story->p.xy()) : at;
        if (len2(site-at)>28*28 && map.contains(site,6)) {
            map.segment(c,at,site,1.5f,SeaGlass);
            c.rect(site-V2{5,5},{10,10},Ink,1,4);
            c.rect(site-V2{3,3},{6,6},SeaGlass,1,3);
        }
        marker(c,at,true);
        c.rect(at-V2{1.5f,1.5f},{3,3},Paper,1,1.5f);
    }

    if (const auto* pin = game.nav.goal(); pin && pin->seat<0 && (!stop || len2(pin->p-stop->p)>=1.f)) {
        const V2 target = map.project(pin->p.xy());
        if (map.contains(target,12)) marker(c,target,true);
    }
    const auto fallback = atlasNames(c,map,game,selected ? nullptr : stop,player,events,hovered ? hovered : selected,freePin,
                                     streetStart,overlayStart,markerStart);
    atlasSymbols(c,game,events,friends,selected);
    if (map.contains(player,15)) {
        if (game.pilot.active) planeMark(c,player,24,Cyan,dir(game.player.yaw));
        else if (game.skipper.active) bowMark(c,player,26,Cyan,dir(game.player.yaw));
        else c.playerMark(player,dir(game.player.yaw),1.17f);
    }
    // Show exactly where a click would land before it is made.
    const bool aiming = c.overMap(c.pointer) && !c.buttonAt(c.pointer)
                     && !(pinned && len2(c.pointer-map.project(game.mapCursor))<18*18);
    if (pinned) atlasPin(c,map,map.project(game.mapCursor),map.project(pinned->p.xy()),
                         aiming ? std::string_view{} : pinned->name,Amber);
    if (aiming) {
        const Spawn& lane = laneUnder(game,c.worldAt(c.pointer));
        if (lane.road>=0) {
            const std::string& street = game.city->roads[lane.road].name;
            atlasPin(c,map,c.pointer,map.project(lane.p.xy()),street.empty() ? "Waypoint" : std::string_view(street),Paper);
        }
    }

    constexpr float feet[]{10,20,50,100,200,500,1000,2000,2640,5280};
    float meters = 10*MetersPerFoot;
    for (float value : feet) {
        if (value*MetersPerFoot*map.east.x>102) break;
        meters = value*MetersPerFoot;
    }
    const float length = meters*map.east.x;
    const V2 key = map.origin+V2{16,map.size.y-19};
    c.rect(key-V2{1,1},{length+2,4},Ink,.94f);
    c.rect(key-V2{1,5},{4,7},Ink,.94f);
    c.rect(key+V2{length-3,-5},{4,7},Ink,.94f);
    c.rect(key,{length,2},Silver);
    c.rect(key-V2{0,4},{2,5},Silver);
    c.rect(key+V2{length-2,-4},{2,5},Silver);
    const auto scale = distanceLabel(meters);
    const V2 label = key+V2{length+9,-8};
    for (V2 shift : {V2{-1,0},V2{1,0},V2{0,-1},V2{0,1}})
        c.text(label+shift,scale,15,Ink,Align::Left,1,Typeface::Emphasis);
    c.text(label,scale,15,Paper,Align::Left,1,Typeface::Emphasis);
    return hovered ? fallback : std::string_view{};
}

void atlas(Canvas& c,const Game& game,bool stacked) {
    const V2 area{std::min(c.width-28,1690.f),std::min(c.height-24,stacked ? 1270.f : 900.f)};
    const V2 p = (V2{c.width,c.height}-area)*.5f;
    c.glass(p,area,20,.74f);
    c.rect(p+V2{1,1},area-V2{2,2},0x081521,.94f,19);
    const auto* stop = game.mapGoal();
    const int mate = game.mapFriend();
    const int garage = game.mapGarage();
    const bool travel = game.mapJump() || game.mapPark()>=0;
    const int course=game.mapRace();
    const bool chase=course>=0 && game.mapCourses()[course].pursuit>0;
    const bool event = course>=0 || travel || mate>=0 || garage>=0;
    const auto blocked=mate>=0 ? game.travelBlock(mate) : std::string_view{};
    const bool quick=game.showQuickTP();
    const auto targets=quick ? game.teleportTargets() : std::uint8_t{};
    const Route* route = stop && game.mode()==Mode::Road ? &preview(game,*stop) : nullptr;
    const StorySite* story = nullptr;
    for (const auto& site : stories()) {
        if (int(site.zone)==game.selection) {
            story = &site;
            break;
        }
    }
    const auto* active = game.nav.goal();
    const int districts=int(destinations().size()), rows=districts+1+int(quick)+int(active!=nullptr);
    const float width=stacked ? 242.f : clamp(area.x*.20f,238.f,258.f);
    const V2 panel=stacked ? V2{area.x-28,376} : V2{width+32,area.y-28};
    const V2 corner=p+area-panel-V2{14,14}, title=corner+V2{16,14};
    const V2 top=title+V2{0,48};
    const float pitch=(panel.y-(stacked ? 76.f : 302.f))/rows;
    const V2 list=top+V2{0,quick ? pitch : 0},rowSize{width,pitch-2};
    const V2 notes=stacked ? top+V2{width+24,0} : top+V2{0,pitch*rows+17};
    const float notesWidth=stacked ? panel.x-width-56 : width;
    const V2 origin=p+V2{7,7},extent=area-V2{14,14};
    const V2 size=extent-(stacked ? V2{0,panel.y+68} : V2{panel.x+17,52});
    const Chart map=atlasChart(c,game,origin,size);
    const bool chosen = game.mapRouteSelected();
    const auto fallback=atlasMap(c,game,map,extent,active ? (chosen ? route : &game.nav.route) : nullptr,story,game.movingPin() && !event);

    const bool pad = game.gamepad;
    const bool pin = !game.onList();
    const float keyHeight = stacked ? 18.f : 14.f;
    const V2 bar=origin+V2{8,size.y+7};
    c.rect(origin+V2{0,size.y},{size.x,52},0x0b1926,.92f,10);
    auto square = [&](float x,Action action,std::string_view text,float w) {
        c.button(bar+V2{x,0},{w,38},action);
        c.text(bar+V2{x+w*.5f,text.size()==1 ? 7.f : 10.f},text,text.size()==1 ? 21.f : 17.f,Paper,Align::Center);
    };
    square(0,Action::ZoomOut,"-",38);
    square(44,Action::ZoomIn,"+",38);
    square(88,Action::Fit,"Fit",53);
    const float available = size.x-16-141-110;
    const auto zoom = pairOf(game,Action::ZoomOut,Action::ZoomIn)+"  Zoom";
    const std::string move=pin ? (pad ? "Stick" : directions(game))+"  Move pin" :
        (pad ? "D-pad" : pairOf(game,Action::Prev,Action::Next))+"  Select";
    std::string help=move+(pad ? "     "+zoom+"     "+std::string(game.key(Action::Pin))+"  Center" :
                                "     Drag  Pan     Scroll  Zoom     Click  Pin");
    const float hint = stacked ? 18.f : 16.f;
    if (available < textWidth(help,hint)+22) help=move+(pad ? "     "+zoom : "     Scroll  Zoom");
    if (!fallback.empty()) help = fallback;
    const float hintSize = std::min(hint,(available-12)/textWidth(help,1));
    c.text(bar+V2{141+available*.5f,19-hintSize*.54f},help,hintSize,fallback.empty() ? Silver : Amber,Align::Center);
    menuAction(c,bar+V2{size.x-16-110,0},{110,38},Action::Back,"Close",game.key(Action::Back),keyHeight);
    c.rect(corner,panel,pin ? Silver : Cyan,pin ? .19f : .80f,16);
    c.rect(corner+V2{1,1},panel-V2{2,2},0x101e2c,.97f,15);
    menuTitle(c,title,game.screen == Screen::Routes ? "Routes" : "City atlas",30);
    const std::string control=pin ? std::string(game.key(Action::Areas))+"  Presets" :
                                  (pad ? "Left" : std::string(game.key(Action::Left)))+"  Map";
    const float shortcut=std::min(16.f,(panel.x-164)/textWidth(control,1,Typeface::Emphasis));
    c.text(title+V2{panel.x-32,16-shortcut*.54f},control,shortcut,Cyan,Align::Right,1,Typeface::Emphasis);
    c.line(title+V2{0,38},title+V2{panel.x-32,38},1,Paper,.15f);
    if (event && mate<0 && stop) c.note = stop->name; // Only what belongs to the city.
    c.offer(Action::Adjust,-1,"Map");
    if (quick) quickTPRow(c,game,top,rowSize,targets);
    for (int i=0; i<districts; ++i) {
        const bool selected = i==game.selection;
        const auto name = destinations()[i].name;
        const auto distance = selected && route && !route->line.empty() ? distanceLabel(route->distance) : "";
        menuRow(c,list+V2{0,float(i)*pitch},rowSize,name,!pin && selected,distance,game.nav.destination==i,i);
        c.buttons.back().label.clear(); // A phone moves the map itself.
    }
    menuRow(c,list+V2{0,float(districts)*pitch},rowSize,pad ? "Nearest garage" : "Garage",!pin && garage>=0,{},false,-1,
            Action::Garage,game.key(pad ? Action::MapGarage : Action::Garage));
    if (active)
        menuRow(c,list+V2{0,float(districts+1)*pitch},rowSize,"Clear route",game.selection==districts,{},false,districts,
                Action::ClearRoute,game.key(Action::ClearRoute));
    if (!stacked) c.line(notes-V2{0,10},notes+V2{notesWidth,-10},1,Paper,.15f);
    if (story) {
        c.text(notes,story->name,21,SeaGlass,Align::Left,1,Typeface::Emphasis);
        paragraph(c,notes+V2{0,29},story->story,notesWidth,stacked ? 16.f : 14.5f);
    } else if (stop) {
        const auto district = zoneName(zoneAt(stop->p.xy()));
        const bool levels = !event && game.movingPin() && game.mapLevels.size()>1;
        if (levels) {
            // Levels are ordered from highest to lowest. Keep the active row
            // in view if a future junction has more than three decks.
            c.text(notes,district,17,Silver);
            const int count = int(game.mapLevels.size());
            const int first = std::clamp(game.mapLevel-1,0,std::max(0,count-3));
            for (int i=first; i<std::min(count,first+3); ++i) {
                const Spawn& level = game.mapLevels[i];
                const bool selected = i==game.mapLevel;
                std::string_view name = selected ? stop->name : std::string_view{};
                if (name.empty() && level.road>=0) name = game.city->roads[level.road].name;
                if (name.empty()) name = "Waypoint";
                const std::string height = whole(level.p.z/MetersPerFoot)+" ft";
                const RGB color = selected ? Cyan : Silver;
                const auto face = selected ? Typeface::Emphasis : Typeface::Label;
                const float font = (selected ? 19.f : 17.f)+(stacked ? 2.f : 0.f);
                const float room = notesWidth-28-textWidth(height,font,face);
                const float h = std::min(font,room/textWidth(name,1,face));
                const V2 row = notes+V2{0,39.f+28*(i-first)};
                if (selected) {
                    c.line(row+V2{2,-4},row+V2{7,0},2,Cyan);
                    c.line(row+V2{2,4},row+V2{7,0},2,Cyan);
                }
                c.text(row+V2{16,-h*.54f},name,h,color,Align::Left,1,face);
                c.text(row+V2{notesWidth,-font*.54f},height,font,color,Align::Right,1,face);
            }
            menuAction(c,notes+V2{0,32.f+28*std::min(count,3)},{notesWidth,39},
                       Action::Level,"Switch level",game.key(Action::Level),keyHeight);
        } else {
            const auto face = event ? Typeface::Emphasis : Typeface::Label;
            c.text(notes,stop->name,std::min(21.f,notesWidth/textWidth(stop->name,1,face)),
                   mate>=0 ? Room::colors[mate] : chase ? 0xff896b : course>=0 ? AtlasYellow : garage>=0 ? Paper : event ? JumpOrange : SeaGlass,Align::Left,1,face);
            const int won=course>=0 ? game.records.beaten(game.mapCourses()[course]) : -1;
            const std::string detail = won>=0 ? std::string(Race::levels[won])+" won" : whole(stop->p.z/MetersPerFoot)+" ft";
            c.text(notes+V2{0,30},blocked.empty() ? std::string(district)+"   /   "+detail : std::string(blocked),17,Silver);
        }
        if (route && !route->line.empty()) {
            const float y = levels ? 0.f : 30.f;
            c.text(notes+V2{notesWidth,y},distanceLabel(route->distance),17,Amber,Align::Right);
        } else if (game.mode()!=Mode::Road) {
            c.text(notes+V2{notesWidth,levels ? 0.f : 30.f},distanceLabel(len(stop->p.xy()-game.player.p.xy())),17,Amber,Align::Right);
        }
    }
    const V2 buttons{notes.x,corner.y+panel.y-55};
    if (quick && game.selection==QuickTPRow) {
        menuAction(c,buttons,{notesWidth,39},Action::Teleport,std::popcount(targets)>1 ? "Choose friend" : "Teleport",
                   game.key(Action::Teleport),keyHeight,targets!=0);
        c.buttons.back().label.clear(); // The phone already offers the Quick TP row.
        return;
    }
    if (!stop) return;
    const float split = notesWidth*(travel ? .47f : .53f);
    menuAction(c,buttons,{split,39},Action::Teleport,
               travel ? "Travel" : "Teleport",game.key(Action::Teleport),keyHeight,blocked.empty());
    menuAction(c,buttons+V2{split+7,0},{notesWidth-split-7,39},Action::SetRoute,
               chosen ? "Clear route" : event ? "Directions" : "Set pin",game.key(Action::SetRoute),keyHeight);
}
} // namespace

static bool keyShape(std::string_view key) {return key=="Cross" || key=="Circle" || key=="Square" || key=="Triangle";}

float keyWidth(std::string_view key, float height) {
    return keyShape(key) ? height*.8f : textWidth(key,height,Typeface::Emphasis);
}

// The shapes are Phosphor Bold on its 256-unit grid.
void keyMark(Canvas& c, V2 middle, std::string_view key, float height, RGB color, float alpha) {
    if (!keyShape(key)) {
        c.text(middle-V2{0,.5f*height+.5f},key,height,color,Align::Center,alpha,Typeface::Emphasis);
        return;
    }
    const float scale = height*1.15f/256;
    const auto trace = [&](std::initializer_list<V2> points) {
        const V2* last = nullptr;
        for (const V2& p : points) {
            if (last) c.line(middle+(*last-V2{128,128})*scale,middle+(p-V2{128,128})*scale,24*scale,color,alpha);
            last = &p;
        }
    };
    if (key=="Cross") {
        trace({{200,56},{56,200}});
        trace({{56,56},{200,200}});
    } else if (key=="Square") trace({{40,40},{216,40},{216,216},{40,216},{40,40}});
    else if (key=="Triangle") trace({{128,32},{236,216},{20,216},{128,32}});
    else for (int i=0; i<24; ++i) trace({V2{128,128}+dir(i*Tau/24)*96,V2{128,128}+dir((i+1)*Tau/24)*96});
}

void menuNotice(Canvas& c, const Game& game, V2 origin, V2 size) {
    // A tall panel leaves less room than this needs, but nothing stands in its own margin.
    const float top = std::min(origin.y+size.y+6,c.height-40);
    const bool news = game.noticeTime > 0 && !game.notice.empty();
    if (!news && (!game.room.waiting || game.invitation())) {
        invitation(c,game,{origin.x+(size.x-invitationWidth(game))*.5f,top},34,.9f);
        return;
    }
    const std::string_view text = news ? std::string_view(game.notice) : Room::Held;
    const float noticeSize = std::clamp((size.x-36)/textWidth(text,1),14.f,17.f);
    const float noticeWidth = textWidth(text,noticeSize)+36;
    const V2 at{origin.x+size.x*.5f,top};
    c.glass(at-V2{noticeWidth*.5f,0}, {noticeWidth,34}, 11, .68f);
    c.text(at+V2{0,17-noticeSize*.54f}, text, noticeSize, Amber, Align::Center, 1, Typeface::Emphasis);
}

Canvas drawInterface(const Game& game, float width, float height) {
    Canvas c{width,height,{}};
    c.screen = game.screen;
    if (width <= 0 || height <= 0) return c;
    streetSpots(game.city); // Found while the game starts, so the first look at the map does not wait.

    // Author at a 720-unit short side. Stack the atlas below its map in portrait. The pause menu leaves room for the music bar.
    const bool atlasScreen = game.screen == Screen::Atlas || game.screen == Screen::Routes;
    const bool stacked = atlasScreen && width/height < 1.25f;
    const bool pause = game.screen == Screen::Pause;
    const float whole = std::min(width,height)/720, room = pause ? whole*game.music.room() : 0.f;
    float scale = stacked ? std::min(width/680, height/1000) : std::min(width,height-room)/720;
    if (game.screen == Screen::Handling)
        scale = std::max(scale,std::min({1.f,width/(HandlingSize.x+44),height/(HandlingSize.y+44)}));
    c.width /= scale;
    c.height = (height-room)/scale;
    const V2 pointer{game.pointer.x*width,game.pointer.y*height};
    if (!game.gamepad) c.pointer = pointer/scale;
    const auto parcels = game.screen == Screen::Atlas ? game.city->lots.size() : 0;
    c.items.reserve(atlasScreen ? 3072+parcels : game.screen == Screen::Drive && game.hud ? 1536 : 128);
    switch (game.screen) {
        case Screen::Photo:
            drive(c,game);
            c.title = "Photo";
            c.offer(Action::Confirm,-1,"Take photo",{},true);
            c.offer(Action::Adjust,-1,"Camera");
            c.offer(Action::Time,-1,"Time & weather");
            c.offer(Action::Back,-1,"Back");
            break;
        case Screen::Drive:
            drive(c,game);
            if (game.hud || (game.race.active && game.race.mode==Race::Mode::Escape)) friendTags(c,game); // The warning of a hunter stays.
            if (game.mode()!=Mode::Plane && (!game.race.active || game.race.repair)) c.offer(Action::Repair,-1,"Repair");
            c.offer(Action::Camera,-1,"View");
            break;
        case Screen::Pause: pauseMenu(c,game); break;
        case Screen::AppIcon: appIconMenu(c,game); break;
        case Screen::QuickTP: quickTPMenu(c,game); break;
        case Screen::Phone: phoneMenu(c,game); break;
        case Screen::Handling: handlingMenu(c,game); break;
        case Screen::Transmitter: transmitterMenu(c,game); break;
        case Screen::Controls: controlsMenu(c,game); break;
        case Screen::Time: timeMenu(c,game); break;
        case Screen::Garage: garage(c,game); break;
        case Screen::Race: raceMenu(c,game); break;
        case Screen::Room: roomMenu(c,game); break;
        case Screen::Routes:
        case Screen::Atlas:
            atlas(c,game,stacked);
            if (game.showQuickTP() && game.noticeTime>0)
                menuNotice(c,game,c.mapOrigin,{c.mapSize.x,c.mapSize.y-(invitationWidth(game)>0 ? 106.f : 56.f)});
            invitation(c,game,c.mapOrigin+V2{(c.mapSize.x-invitationWidth(game))*.5f,c.mapSize.y-60},48,.95f);
            break;
    }
    const auto enlarge = [](Canvas& canvas, float by) {
        for (auto& button : canvas.buttons) {
            button.p *= by;
            button.size *= by;
        }
        for (Draw& item : canvas.items) {
            item.a *= by;
            item.b *= by;
            item.c *= by;
            if (item.kind != Glyph::Triangle) item.size *= by;
        }
    };
    enlarge(c,scale);
    c.width = width;
    c.height = height;
    c.pointer *= scale;
    c.mapOrigin *= scale;
    c.mapSize *= scale;
    c.mapScale *= scale;
    if (game.paused() && game.screen != Screen::Photo && game.music.phase != Music::None) {
        Canvas below{width/whole,height/whole,{}};
        if (!game.gamepad) below.pointer = pointer/whole;
        const auto music = musicPlace(below,game);
        musicBar(below,game,music.middle,music.width);
        if (pause) { // On any other page it is only on its way out.
            // In the corner, clear of the panel's margin, and in line with the bar.
            const float corner = clamp(.04f*below.width-34,6,Music::Margin), side = 32;
            const float y = lerp(corner+.5f*side,Music::Margin+.5f*Music::Height,sat(game.music.grow.x));
            musicButton(below,game,{below.width-corner-side,below.height-y-.5f*side},{side,side});
        }
        enlarge(below,whole);
        c.items.insert(c.items.end(),std::make_move_iterator(below.items.begin()),std::make_move_iterator(below.items.end()));
        if (pause) {
            c.buttons.insert(c.buttons.end(),below.buttons.begin(),below.buttons.end());
            c.overMusic = below.overMusic;
        }
    }
    return c;
}
} // namespace night

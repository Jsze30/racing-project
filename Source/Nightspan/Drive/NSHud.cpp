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
    // The parent panel already blurs the scene. Nested buttons add a tinted
    // glass face and a narrow catching edge without spending a second pass.
    const float radius = std::min(11.f,size.y*.28f);
    const RGB edge = selected ? Cyan : Paper;
    rect(p,size,edge,selected ? .66f : hover ? .46f : .15f,radius);
    rect(p+V2{1,1},size-V2{2,2},selected ? 0x123b48 : 0x0b1823,
         hover ? .60f : selected ? .84f : .76f,radius-1);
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
    // Shore vertices lie on 10 m rows. Sample inside each band and extend
    // both banks to its edges, so even the narrow tip of the island survives.
    static const auto water = [] {
        std::vector<std::array<V2,4>> strips;
        std::vector<std::pair<V2,V2>> walls;
        std::vector<float> top, bottom, previous, ends;
        auto banks = [](float y, std::vector<float>& row) {
            row.clear();
            bool wet = false;
            for (float x=-3200; x<=3200; x+=32) {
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
        };
        constexpr float step = 10;
        for (float y=-2700; y<2700; y+=step) {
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
            walls.emplace_back(strip[0],strip[3]);
            walls.emplace_back(strip[1],strip[2]);
        }
        if (!previous.empty()) {
            walls.emplace_back(V2{-3200,2700},V2{previous.front(),2700});
            walls.emplace_back(V2{previous.back(),2700},V2{3200,2700});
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
    constexpr RGB basin = 0x0b3a49;
    for (const auto& s : water.first) {
        if (!visible({std::min(s[0].x,s[3].x),s[0].y},{std::max(s[1].x,s[2].x),s[2].y})) continue;
        map.fill(c,{map.project(s[0]),map.project(s[1]),map.project(s[2]),map.project(s[3])},basin);
    }
    // The outer harbor continues past the southern edge of the street grid.
    if (map.center.y+radius>2700) {
        const V2 a{map.center.x-radius,2700}, b{map.center.x+radius,2700};
        const V2 depth{0,map.center.y+radius-2700};
        map.fill(c,{map.project(a),map.project(b),map.project(b+depth),map.project(a+depth)},basin);
    }
    for (const auto& [from,to] : water.second) {
        if (!visible(from,to)) continue;
        const V2 a = map.project(from), b = map.project(to);
        if (scale>.22f) {
            const V2 normal = right(unit(b-a));
            const V2 edge = normal*std::min(9.f,scale*4);
            map.fill(c,{a-edge,b-edge,b+edge,a+edge},0x205060);
        }
        const float weight = clamp(.9f+scale*.5f,1,3);
        if (map.contains(a,weight+1) && map.contains(b,weight+1)) c.line(a,b,weight,0x5795a2);
        else {
            const V2 edge = right(unit(b-a))*(weight*.5f);
            map.fill(c,{a-edge,b-edge,b+edge,a+edge},0x5795a2);
        }
    }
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
    auto building = [&](const Lot& lot) {
        const V2 p = map.project(lot.base.xy());
        const V2 size = lot.size*scale;
        const bool landmark = lot.landmark != Landmark::None;
        const float shortSide = std::min(size.x,size.y);
        if (!landmark && shortSide<.85f) return;
        const float halfDiagonal = .5f*len(size);
        if (!map.contains(p,-halfDiagonal-(local ? 0 : 16))) return;
        const V2 axis = rotate(map.east/scale,lot.yaw);
        const V2 a = axis*(size.x*.5f), b = right(axis)*(size.y*.5f);
        if (local) {
            const RGB color = landmark ? 0x518b91 : lot.height>65 ? 0x304857 : 0x223440;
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
        const RGB fill = landmark ? 0x539897 : mixColor(0x344e65,0x577590,height);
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
            if (depth>.65f) face(p,a,b,0x1d344a);
            face(roof,a,b,fill);
            return;
        }
        const V2 x = dot(a,lift)<0 ? a : -a, y = dot(b,lift)<0 ? b : -b;
        auto wall = [&](V2 u,V2 v) {
            const RGB shade = u.x>u.y ? 0x284259 : 0x1a3045;
            map.fill(c,{p+u-v,p+u+v,roof+u+v,roof+u-v},shade);
        };
        wall(x,y);
        wall(y,x);
        const float rim = clamp(scale*.38f,.9f,2);
        const RGB lip = landmark ? 0x97d3c8 : mixColor(fill,Silver,.24f);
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
    chartCells(map,city,[&](const Cell& cell) {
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
        if (map.contains(a,width+1) && map.contains(b,width+1)) c.line(a,b,width,color);
        else {
            const V2 edge = right(unit(b-a))*(width*.5f);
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
                    stroke(point(start,offset),point(end,offset),weight,amber ? 0xacc2ca : 0xd1dfe4);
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
        if (local) return r.wide() ? 6.f : r.kind==Street::Avenue ? 4.4f : r.kind==Street::Local ? 2.3f : 3.1f;
        const float minimum = r.wide() ? 3.8f : r.kind==Street::Avenue ? 2.3f :
                              r.kind==Street::Local ? 1.25f : 1.85f;
        return std::max(minimum,2*r.halfWidth*scale);
    };
    auto ribbon = [&](std::size_t road, float weight, RGB color) {
        const float half = weight*.5f;
        for (std::size_t i=first[road]; i<first[road+1]; ++i) {
            const Draw& line = lines.items[i];
            const V2 a = line.a, b = line.b;
            // Native line caps extend by half a stroke in each direction.
            const float margin = 1.42f*half+1;
            if (weight<=7 && chartLayer(city.roads[owner[road]],0)<=0 && map.contains(a,margin) && map.contains(b,margin)) {
                c.line(a,b,weight,color);
                continue;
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
        if (local) { ribbon(i,4.4f,0x516679); continue; }
        const float w = width(r);
        ribbon(i,w+2,0x102733);
        ribbon(i,w,0x395767);
        const V2 start = map.project(r.path.front().xy());
        const V2 axis = unit(map.project(r.path.back().xy())-start);
        const float step = std::max(12.f,12*scale);
        for (auto j=first[i]; j<first[i+1]; ++j) {
            const Draw& line = lines.items[j];
            const float lo = dot(line.a-start,axis), hi = dot(line.b-start,axis);
            for (float s=std::floor(lo/step)*step; s<hi; s+=step) {
                const float a = std::max(s,lo), b = std::min(s+step*.55f,hi);
                if (b>a) map.segment(c,start+axis*a,start+axis*b,clamp(.38f*w,1.2f,4),0x97b6c5);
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
            const RGB color = avenue ? 0xa3bcca : r.kind==Street::Ridge ? 0x88a6b7 : 0x7590a2;
            ribbon(i,width(r),local ? (avenue ? 0x9fb4be : color) : mixColor(color,avenue ? 0x658292 : 0x506978,close));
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
            const float w=width(r);
            const RGB deck=mixColor(0x9ccad3,0xa8ebd2,smooth(2,26,float(layer)));
            ribbon(i,w,ramp ? mixColor(0x97bec6,0x658b95,close) : mixColor(deck,0x638996,close));
            if (r.wide() && w>=5) ribbon(i,local ? 1.4f : std::max(1.f,scale*2),0x315863);
        }
        if (!local) streetPaint(c,map,city,layer);
    }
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
    // Keep the exact road position visible through the center of the ring.
    const float r = focused ? 8.f : 5.5f;
    auto disk = [&](float radius,RGB color,float alpha) {
        c.rect(p-V2{radius,radius},{radius*2,radius*2},color,alpha,radius);
    };
    if (focused) disk(r+6,Amber,.17f);
    disk(r+2,Ink,.94f);
    disk(r,focused ? Amber : Paper,1);
    disk(r-3,Ink,.93f);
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
    if (const auto* destination = nav.goal()) {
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
    const Destination* destination = nav.goal();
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
        ? (game.gamepad ? "Stop, hold LT and tap X to drive forward" : "Hold W to brake and drive forward")
        : (game.gamepad ? "RT  Drive    LT  Brake    Left stick  Steer    D-pad up  Garage    Menu  Help"
                        : "W  Drive    S  Brake / reverse    A / D  Steer    G  Garage    M  Map");
    // Keep the launch hint between the map and speedometer, clear of the car.
    const float afterMap = inset.x + MiniMapSize.x + 12;
    const float available = c.width - inset.x - GaugeSize.x - 12 - afterMap;
    if (firstDrive && textWidth(controls,17)+32 > available) {
        if (game.player.gear < 0)
            controls = game.gamepad ? "LT + X  Drive forward" : "W  Drive forward";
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
             std::string_view value = {}, bool active = false, int index = -1) {
    c.button(p, size, Action::Select, index, focus);
    const float desired = size.y < 40 ? 18 : 20;
    const float room = size.x-26-(value.empty() ? 0 : textWidth(value,desired-2)+13);
    const float height = std::min(desired, room/std::max(1.f,textWidth(label,1)));
    const float y = p.y + (size.y-height)*.5f-1;
    c.text({p.x+13,y}, label, height, active ? SeaGlass : Paper);
    c.text({p.x+size.x-13,y+1}, value, height-2, focus ? Cyan : Silver, Align::Right);
}

void menuAction(Canvas& c, V2 p, V2 size, Action command, std::string_view label,
                std::string_view key) {
    c.button(p, size, command);
    const float y = p.y + size.y*.5f;
    c.text({p.x+12,y-9}, label, 17, command == Action::Confirm ? Cyan : Paper);
    c.text({p.x+size.x-12,y-8}, key, 15, Silver, Align::Right);
}

void menuFooter(Canvas& c, const Game& game, V2 at, float width, std::string_view action) {
    const float split = width*.56f;
    menuAction(c, at, {split,38}, Action::Confirm, action, game.gamepad ? "A" : "Space");
    menuAction(c, at+V2{split+8,0}, {width-split-8,38}, Action::Back, "Back", game.gamepad ? "B" : "Esc");
}

void adjustmentHints(Canvas& c, const Game& game, V2 at, float width) {
    c.text(at, game.gamepad ? "D-pad up/down" : "W / S   Move", 15, Silver);
    c.text(at+V2{width,0}, game.gamepad ? "D-pad left/right   Adjust" : "A / D   Adjust", 15, Silver, Align::Right);
}

void garage(Canvas& c, const Game& game) {
    const int selected = std::clamp(game.selection, 0, ModelCount-1);
    constexpr float width = 282, step = 41;
    constexpr float details = 56 + ModelCount*step;
    constexpr V2 size{width+36,details+246};
    // Leave the center of the orbit clear even on a square or portrait display.
    const V2 origin{std::min(c.width*.05f,c.width*.5f-size.x-20),
                    c.height > c.width ? c.height*.05f : (c.height-size.y)*.5f};
    c.glass(origin, size, 22, .64f);
    const V2 p = origin + V2{18,18};
    c.text(p, "Garage", 32, Paper);
    c.text(p+V2{width,10}, game.gamepad ? "D-pad up/down" : "W / S   Browse", 16, Silver, Align::Right);
    for (int i = 0; i < ModelCount; ++i) {
        const auto model = static_cast<Model>(i);
        menuRow(c, p+V2{0,48.f+i*step}, {width,36}, spec(model).name, i == selected,
                game.gamepad ? "" : std::to_string(i+1), model == game.player.model, i);
    }

    const Spec& car = spec(static_cast<Model>(selected));
    const V2 info = p+V2{0,details};
    paragraph(c, info, car.description, width, 16);
    constexpr float KilogramsPerPound = .45359237f;
    c.text(info+V2{0,64}, whole(car.mass / KilogramsPerPound)+" lb", 17, Paper);
    c.text(info+V2{width,64}, whole(car.redline)+" rpm", 17, Silver, Align::Right);

    const V2 paint = info+V2{0,96};
    c.text(paint+V2{0,9}, "Paint", 17, Paper);
    c.button(paint+V2{48,0}, {46,36}, Action::Left);
    c.text(paint+V2{71,9}, game.gamepad ? "Left" : "A", 16, Paper, Align::Center);
    c.button(paint+V2{width-46,0}, {46,36}, Action::Right);
    c.text(paint+V2{width-23,9}, game.gamepad ? "Right" : "D", 16, Paper, Align::Center);
    for (int i = 0; i < FinishCount; ++i) {
        const V2 at = paint+V2{102.f+18*i,6};
        c.buttons.push_back({at-V2{0,6},{18,36},Action::Paint,i});
        if (i == game.previewFinish || c.buttons.back().contains(c.pointer))
            c.rect(at, {18,24}, i == game.previewFinish ? Cyan : Paper, 1, 5);
        c.rect(at+V2{1.5f,1.5f}, {15,21}, Ink, .8f, 4);
        c.rect(at+V2{3,3}, {12,18}, paintColor(car.model,i), 1, 3);
    }
    c.text(info+V2{0,144}, game.gamepad ? "Right stick   Orbit" : "Drag to orbit", 16, Silver);
    c.text(info+V2{width,144}, game.gamepad ? "LT / RT   Zoom" : "Wheel to zoom", 16, Silver, Align::Right);
    menuFooter(c, game, info+V2{0,172}, width, "Drive");
}

void pauseMenu(Canvas& c, const Game& game) {
    constexpr std::string_view options[]{"Resume", "Garage", "City atlas", "Graphics", "Instruments",
                                         "Time & weather", "Repair vehicle", "Handling", "Quit"};
    constexpr float hints = 57 + std::size(options)*42;
    constexpr V2 size{676,hints+117};
    const V2 origin = (V2{c.width,c.height}-size)*.5f;
    const V2 p = origin+V2{22,22};
    c.glass(origin, size, 22, .64f);
    c.rect(p+V2{310,0}, {1,size.y-44}, Paper, .18f);
    c.text(p, "Paused", 34, Paper);
    const auto time = timeLabel(game);
    for (int i = 0; i < int(std::size(options)); ++i) {
        std::string_view value;
        if (i == 3) value = game.quality == Quality::Core ? "Core   30 FPS" : "High   60 FPS";
        if (i == 4) value = game.hud ? "On" : "Off";
        if (i == 5) value = time;
        if (i == 6) value = game.player.damage.revision ? "Damaged" : "Intact";
        if (i == 7) value = "Sensitivity";
        menuRow(c, p+V2{0,51.f+i*42}, {286,37}, options[i], game.selection == i, value, false, i);
    }
    adjustmentHints(c, game, p+V2{0,hints}, 286);
    menuFooter(c, game, p+V2{0,hints+35}, 286, "Select");
    if (game.noticeTime > 0 && !game.notice.empty()) {
        const float width = std::min(632.f,textWidth(game.notice,18)+36);
        const V2 at = origin+V2{size.x*.5f,size.y+12};
        c.glass(at-V2{width*.5f,0}, {width,46}, 16);
        c.text(at+V2{0,13}, game.notice, std::min(18.f,(width-36)/textWidth(game.notice,1)), Amber, Align::Center);
    }

    constexpr std::string_view bindings[][3]{
        {"Drive / brake","W / S","RT / LT"}, {"Steer","A / D","Left stick"}, {"Handbrake","Space","A"},
        {"Reverse","Brake and keep holding S","Stop, hold LT + tap X"}, {"Camera","C","Y"},
        {"Look around","Mouse","Right stick"}, {"Rear view","Hold R","Hold RB"},
        {"Photo / capture","P / Space","D-pad down / A"}, {"Garage","G or 1-9","D-pad up"},
        {"City atlas","M","D-pad right"}, {"Routes","Tab","Set in city atlas"}, {"Instruments","H","Pause menu"},
        {"Time & weather","T","Pause menu"}, {"Repair","Q","Pause menu"}, {"Recover","Backspace  1 s","D-pad left  1 s"}
    };
    c.text(p+V2{334,10}, "WHILE DRIVING", 16, SeaGlass);
    float y = p.y+51;
    for (const auto& [action,key,pad] : bindings) {
        c.text({p.x+334,y}, action, 17, Silver);
        c.text({p.x+632,y}, game.gamepad ? pad : key, 17, Paper, Align::Right);
        y += 31;
    }
}

constexpr V2 HandlingSize{498,480};

void handlingMenu(Canvas& c, const Game& game) {
    constexpr float width = HandlingSize.x-44, side = 64, gap = 8, middle = width-2*(side+gap);
    const V2 origin = (V2{c.width,c.height}-HandlingSize)*.5f;
    const V2 p = origin+V2{22,22};
    c.glass(origin, HandlingSize, 22, .64f);
    c.text(p, "Handling", 34, Paper);

    const std::pair<std::string_view,int> settings[]{
        {"Acceleration",game.handling.acceleration},
        {"Braking",game.handling.braking},
        {"Steering",game.handling.steering},
        {"Crash damage",game.handling.crash}
    };
    static_assert(std::size(settings)==Handling::Count);
    for (int i = 0; i < int(std::size(settings)); ++i) {
        const bool focus = game.selection == i;
        const auto& [label,value] = settings[i];
        const int minimum=Handling::minimum(i), maximum=Handling::maximum(i);
        const V2 row = p+V2{0,52.f+74*i};
        const V2 center = row+V2{side+gap,0};
        c.button(row, {side,66}, Action::Left, i);
        c.button(center, {middle,66}, Action::Select, i, focus);
        c.button(row+V2{width-side,0}, {side,66}, Action::Right, i);
        c.text(row+V2{side*.5f,17}, "-", 28, Paper, Align::Center, value == minimum ? .35f : 1.f);
        c.text(row+V2{width-side*.5f,17}, "+", 28, Paper, Align::Center, value == maximum ? .35f : 1.f);
        c.text(center+V2{16,9}, label, 20, Paper);
        c.text(center+V2{middle-16,9}, std::to_string(value)+"%", 20, focus ? Cyan : Silver, Align::Right);

        const V2 track = center+V2{18,46};
        constexpr float span = middle-36;
        const float fill = span*(value-minimum)/(maximum-minimum);
        c.rect(track, {span,4}, Paper, .22f, 2);
        c.rect(track, {fill,4}, focus ? Cyan : SeaGlass, 1, 2);
        c.rect(track+V2{fill-6,-4}, {12,12}, Paper, 1, 6);
        // A tap on either side of the thumb steps toward the pointer.
        if (fill > 6) c.buttons.push_back({track-V2{0,12},{fill-6,28},Action::Left,i});
        if (fill < span-6) c.buttons.push_back({track+V2{fill+6,-12},{span-fill-6,28},Action::Right,i});
    }
    adjustmentHints(c, game, p+V2{0,356}, width);
    constexpr float split = 254;
    menuRow(c, p+V2{0,390}, {split,46}, "Reset defaults", game.selection == Handling::Count,
            game.selection == Handling::Count ? (game.gamepad ? "A" : "Space") : "", false, Handling::Count);
    menuRow(c, p+V2{split+gap,390}, {width-split-gap,46}, "Back", game.selection == Handling::Count+1,
            game.gamepad ? "B" : "Esc", false, Handling::Count+1);
}

void timeMenu(Canvas& c, const Game& game) {
    const bool weather = game.weatherMenu;
    const bool fixed = weather ? game.weather.fixed : game.timeFixed;
    const bool pad = game.gamepad;
    constexpr V2 size{486,200};
    const V2 origin{c.width*.05f,c.height*.95f-size.y};
    c.glass(origin, size, 20, .64f);
    const V2 p = origin+V2{18,18};
    c.text(p, weather ? "Weather" : "Time of day", 22, Paper);
    c.text(p+V2{450,3}, fixed ? "Fixed" : weather ? "Changing" : "Running",
           17, fixed ? Amber : SeaGlass, Align::Right);
    constexpr V2 step{144,36};
    if (weather) {
        c.text(p+V2{0,54}, game.weather.name(), 34, Paper);
        menuAction(c, p+V2{154,54}, step, Action::Left, "Previous", pad ? "D-pad left" : "A");
        menuAction(c, p+V2{306,54}, step, Action::Right, "Next", pad ? "D-pad right" : "D");
    } else {
        c.text(p+V2{0,46}, timeLabel(game), 52, Paper);
        menuAction(c, p+V2{154,32}, step, Action::Left, "-1 hour", pad ? "D-pad left" : "A");
        menuAction(c, p+V2{306,32}, step, Action::Right, "+1 hour", pad ? "D-pad right" : "D");
        menuAction(c, p+V2{154,76}, step, Action::Next, "-5 min", pad ? "D-pad down" : "S");
        menuAction(c, p+V2{306,76}, step, Action::Prev, "+5 min", pad ? "D-pad up" : "W");
    }
    menuAction(c, p+V2{0,126}, {160,38}, Action::Confirm, fixed ? "Resume" : "Freeze", pad ? "A" : "Space");
    menuAction(c, p+V2{168,126}, {160,38}, Action::Weather, weather ? "Time" : "Weather", pad ? "X" : "Tab");
    menuAction(c, p+V2{336,126}, {114,38}, Action::Back, "Back", pad ? "B" : "Esc");
}

// Menu previews must not disturb an existing route until the driver confirms.
const Route& preview(const Game& game, V3 target) {
    static thread_local std::weak_ptr<const City> owner;
    static thread_local V3 from, to;
    static thread_local float yaw = 0, speed = 0;
    static thread_local Route route;
    const Vehicle& v = game.player;
    const float approachYaw = heading(v.travelHeading());
    const float approachSpeed = len(v.velocity.xy());
    if (owner.lock() != game.city || len2(to-target)>0 || len2(from-v.p)>0 ||
        yaw != approachYaw || speed != approachSpeed) {
        owner = game.city;
        from = v.p;
        to = target;
        yaw = approachYaw;
        speed = approachSpeed;
        route = routeTo(*game.city,from,yaw,to,speed);
    }
    return route;
}

Chart atlasChart(Canvas& c,const Game& game,V2 origin,V2 size,const Route* route) {
    V2 lo = game.player.p.xy(), hi = lo;
    auto include = [&](V2 p) {
        lo = {std::min(lo.x,p.x),std::min(lo.y,p.y)};
        hi = {std::max(hi.x,p.x),std::max(hi.y,p.y)};
    };
    for (const Road& road : game.city->roads)
        for (V3 point : road.path) include(point.xy());
    const auto fit = [&]() {
        return std::min((size.x-60)/std::max(1.f,hi.x-lo.x),(size.y-64)/std::max(1.f,hi.y-lo.y));
    };
    const float overview = fit();
    c.mapCenter = game.mapMoved ? game.mapCenter : (hi+lo)*.5f;
    c.mapZoom = game.mapZoom;
    if (!game.mapMoved && !game.movingPin() && game.screen == Screen::Routes && route) {
        lo = hi = game.player.p.xy();
        for (V3 point : route->line) include(point.xy());
        const V2 target = game.mapGoal()->p.xy();
        include(target-V2{560,420});
        include(target+V2{560,420});
        c.mapZoom = std::max(1.f,fit()/overview);
        c.mapCenter = (hi+lo)*.5f;
    }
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
    half += V2{item.size,item.size};
    const float x = std::abs(d.x), y = std::abs(d.y);
    return std::abs(offset.x) < half.x+x && std::abs(offset.y) < half.y+y &&
           std::abs(cross(offset,d)) < half.x*y+half.y*x;
}

V2 atlasNames(Canvas& c, const Chart& map, const City& city, const Destination* stop, V2 player,
              std::size_t streetStart, std::size_t overlayStart, V2 focus) {
    const auto overlayEnd = c.items.size();
    std::vector<std::pair<V2,V2>> placed;
    placed.reserve(destinations().size());
    auto clear = [&](V2 center, V2 half) {
        if (!map.contains(center-half,4) || !map.contains(center+half,4)) return false;
        if (center.y+half.y > map.origin.y+map.size.y-38 && center.x-half.x < map.origin.x+200) return false;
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
        if (!map.contains(at,10)) return;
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
        c.text(top,district.name,16,Paper,Align::Center);
        c.buttons.push_back({center-half,half*2,Action::Select,int(&district-destinations().data())});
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

    // Use names from the drivable graph. Pick the best visible segment
    // rather than flickering labels at every junction as the camera moves.
    if (map.east.x >= .19f) {
        std::vector<std::string_view> labels;
        const V2 center = map.origin+map.size*.5f;
        const V2 reach = map.size*(.5f/map.east.x);
        for (const Road& road : city.roads) {
            if (road.kind==Street::Ramp || road.name.empty() ||
                (road.kind==Street::Local && map.east.x<.45f)) continue;
            if (std::find(labels.begin(),labels.end(),road.name)!=labels.end()) continue;
            const float station = .5f*road.length();
            const V2 mid = road.at(station).xy();
            if (std::abs(mid.x-map.center.x)>reach.x+station || std::abs(mid.y-map.center.y)>reach.y+station) continue;
            const V2 half{textWidth(road.name,14)*.5f+5,10};
            V2 at{};
            float best = std::numeric_limits<float>::infinity();
            for (std::size_t j=1;j<road.path.size();++j) {
                const V2 a = map.project(road.path[j-1].xy()), delta = map.project(road.path[j].xy())-a;
                const V2 q = a+delta*clamp(dot(center-a,delta)/std::max(.001f,len2(delta)),.08f,.92f);
                if (len2(q-center)<best && map.contains(q,10)) {
                    at = q;
                    best = len2(q-center);
                }
            }
            if (!std::isfinite(best)) continue;
            const float offset = std::min(36.f,road.halfWidth*map.east.x)+13;
            for (V2 shift : {V2{0,-offset},V2{0,offset},V2{half.x+offset,0},V2{-half.x-offset,0}}) {
                const V2 p = at+shift;
                if (!clear(p,half+V2{10,7})) continue;
                placed.emplace_back(p,half);
                labels.push_back(road.name);
                const bool major = road.deck!=Deck::Ground || road.kind==Street::Express;
                c.rect(p-half,half*2,Ink,.77f,5);
                c.text(p-V2{0,8},road.name,14,major ? SeaGlass : Silver,Align::Center);
                break;
            }
            if (labels.size()>=12) break;
        }
    }
    return focus;
}

void atlasMap(Canvas& c,const Game& game,const Chart& map,const Route* route,const StorySite* story) {
    c.rect(map.origin-V2{8,8},map.size+V2{16,16},0x809fb8,.29f,16);
    c.rect(map.origin-V2{7,7},map.size+V2{14,14},0x081521,.95f,15);
    harbor(c,map);
    blocks(c,map,*game.city,false);
    const auto streetStart = c.items.size();
    streets(c,map,*game.city,false);
    const auto overlayStart = c.items.size();
    if (route) {
        const float weight = clamp(4+map.east.x,4,10);
        map.path(c,route->line,weight+4,Ink);
        map.path(c,route->line,weight,Amber);
    }
    const V2 player = map.project(game.player.p.xy());
    const Destination* stop = game.mapGoal();
    if (stop && !map.contains(map.project(stop->p.xy()),14)) stop = nullptr;
    for (int i=0; i<int(destinations().size()); ++i) {
        const auto& district = destinations()[i];
        const V2 at = map.project(district.p.xy());
        if (!map.contains(at,10)) continue;
        c.buttons.push_back({at-V2{13,13},{26,26},Action::Select,i});
        if (&district == stop) continue;
        if (c.buttons.back().contains(c.pointer)) c.rect(at-V2{11,11},{22,22},Cyan,.38f,11);
        marker(c,at,false);
    }

    V2 focus{};
    if (stop) {
        const V2 at = map.project(stop->p.xy());
        const V2 site = story ? map.project(story->p.xy()) : at;
        if (len2(site-at)>28*28 && map.contains(site,6)) {
            map.segment(c,at,site,1.5f,SeaGlass);
            c.rect(site-V2{5,5},{10,10},Ink,1,4);
            c.rect(site-V2{3,3},{6,6},SeaGlass,1,3);
        }
        marker(c,at,true);
        const float width = textWidth(stop->name,16)+20;
        const V2 edge = map.origin+map.size;
        focus.x = clamp(at.x,map.origin.x+width*.5f+4,edge.x-width*.5f-4);
        focus.y = at.y + (at.y-map.origin.y<54 ? 35.f : -35.f);
    }
    focus = atlasNames(c,map,*game.city,stop,player,streetStart,overlayStart,focus);
    if (stop) {
        const V2 size{textWidth(stop->name,16)+20,28};
        c.rect(focus-size*.5f,size,Ink,.95f,8);
        c.text(focus-V2{0,9},stop->name,16,Amber,Align::Center);
        c.buttons.push_back({focus-size*.5f,size,Action::Select,game.selection});
    }
    if (map.contains(player,15)) playerMark(c,player,dir(game.player.yaw),1.17f);

    // The crosshair follows the input, the amber marker shows the safe landing.
    const V2 center = map.project(game.mapCursor);
    if (game.movingPin() && map.contains(center,13)) {
        const V2 landing = map.project(game.mapPin.p.xy());
        if (len2(landing-center)>22*22)
            map.segment(c,center+unit(landing-center)*12,landing-unit(landing-center)*9,1.7f,Amber);
        for (const V2 axis : {V2{1,0},V2{0,1},V2{-1,0},V2{0,-1}}) {
            c.line(center+axis*5,center+axis*11,4,Ink,.85f);
            c.line(center+axis*5,center+axis*11,2,Paper,.94f);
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
    c.rect(key-V2{9,13},{length+78,26},Ink,.81f,7);
    c.rect(key,{length,2},Silver);
    c.rect(key-V2{0,4},{2,5},Silver);
    c.rect(key+V2{length-2,-4},{2,5},Silver);
    c.text(key+V2{length+8,-8},distanceLabel(meters),14,Paper);
}

void atlas(Canvas& c,const Game& game,bool stacked) {
    const V2 area{std::min(c.width*.934f,1512.f),std::min(c.height*.916f,stacked ? 1096.f : 788.f)};
    const V2 p = (V2{c.width,c.height}-area)*.5f;
    c.glass(p-V2{17,17},area+V2{34,34},24,.68f);
    const auto* stop = game.mapGoal();
    const Route* route = stop ? &preview(game,stop->p) : nullptr;
    const StorySite* story = nullptr;
    for (const auto& site : stories()) {
        if (int(site.zone)==game.selection) {
            story = &site;
            break;
        }
    }
    const float width = stacked ? 265 : 286;
    const float gap = width+28;
    const V2 list = p+V2{0,stacked ? area.y-340 : 58};
    const V2 notes = list+(stacked ? V2{gap,0} : V2{0,357});
    const float notesWidth = stacked ? area.x-gap : width;
    const V2 origin = p+(stacked ? V2{8,58} : V2{gap,8});
    const V2 size = area-(stacked ? V2{16,478} : V2{gap+8,69});
    const Chart map = atlasChart(c,game,origin,size,route);
    atlasMap(c,game,map,route,story);

    const bool pad = game.gamepad;
    const V2 bar = origin+V2{-8,size.y+22};
    auto square = [&](float x,Action action,std::string_view text,float w) {
        c.button(bar+V2{x,0},{w,38},action);
        c.text(bar+V2{x+w*.5f,7},text,text.size()==1 ? 21.f : 17.f,Paper,Align::Center);
    };
    square(0,Action::ZoomOut,"-",38);
    square(44,Action::ZoomIn,"+",38);
    square(88,Action::Fit,"Fit",53);
    const float available = size.x+16-141-110;
    std::string_view help = pad ? "Stick  Move pin     LT / RT  Zoom     Y  Center" :
                                 "Drag  Pan     Scroll  Zoom     Click  Pin";
    if (available < textWidth(help,16)+22)
        help = pad ? "Stick  Move pin" : "Drag to pan    Click to pin";
    c.text(bar+V2{141+available*.5f,10},help,std::min(16.f,(available-12)/textWidth(help,1)),Silver,Align::Center);
    menuAction(c,bar+V2{size.x+16-110,0},{110,38},Action::Back,game.movingPin() ? "Areas" : "Back",pad ? "B" : "Esc");
    c.text(p,game.screen == Screen::Routes ? "Routes" : "City atlas",33,Paper);
    c.text(p+V2{stacked ? area.x : width,12},"PORT SABLE",15,SeaGlass,Align::Right);
    for (int i=0; i<=int(destinations().size()); ++i) {
        const bool selected = i==game.selection;
        const auto name = i<int(destinations().size()) ? destinations()[i].name : std::string_view("Clear route");
        const auto distance = selected && route && !route->line.empty() ? distanceLabel(route->distance) : "";
        menuRow(c,list+V2{0,float(i)*38},{width,33},name,selected,distance,game.nav.destination==i,i);
    }
    if (story) {
        c.text(notes,story->name,20,SeaGlass);
        paragraph(c,notes+V2{0,29},story->story,notesWidth,15);
    } else if (stop) {
        c.text(notes,stop->name,std::min(21.f,notesWidth/textWidth(stop->name,1)),SeaGlass);
        const std::string location = std::string(zoneName(zoneAt(stop->p.xy())))+"   /   "+
                                     whole(stop->p.z/MetersPerFoot)+" ft";
        c.text(notes+V2{0,30},location,17,Silver);
        if (game.movingPin() && game.mapLevels.size()>1) {
            const std::string level = "Change level    "+std::to_string(game.mapLevel+1)+
                                      " / "+std::to_string(game.mapLevels.size());
            menuAction(c,notes+V2{0,58},{notesWidth,36},Action::Level,level,pad ? "RB" : "L");
        }
        if (route && !route->line.empty()) c.text(notes+V2{notesWidth,30},distanceLabel(route->distance),17,Amber,Align::Right);
    }
    const V2 buttons{notes.x,p.y+area.y-39};
    const bool pin = game.movingPin();
    const std::string_view move = pin ? (pad ? "D-pad  Move pin" : "WASD  Move pin") :
                                        (pad ? "D-pad  District" : "W / S  District");
    const std::string_view control = pin ? (pad ? "Y  Center" : "+ / -  Zoom") :
                                           (pad ? "Right  Map" : "D  Map");
    c.text(buttons-V2{0,32},move,15,pin ? SeaGlass : Silver);
    c.text(buttons+V2{notesWidth,-32},control,15,pin ? Silver : SeaGlass,Align::Right);
    const float split = notesWidth*.53f;
    menuAction(c,buttons,{stop ? split : notesWidth,39},Action::Confirm,stop ? "Set route" : "Clear route",pad ? "A" : "Space");
    if (stop) menuAction(c,buttons+V2{split+7,0},{notesWidth-split-7,39},Action::Teleport,"Teleport",pad ? "X" : "F");
}
} // namespace

Canvas drawInterface(const Game& game, float width, float height) {
    Canvas c{width,height,{}};
    if (width <= 0 || height <= 0) return c;

    // Author at a 720-unit short side. Stack the atlas below its map in portrait.
    const bool atlasScreen = game.screen == Screen::Atlas || game.screen == Screen::Routes;
    const bool stacked = atlasScreen && width/height < 1.25f;
    float scale = stacked ? std::min(width/680, height/1000) : std::min(width,height)/720;
    if (game.screen == Screen::Handling)
        scale = std::max(scale,std::min({1.f,width/(HandlingSize.x+44),height/(HandlingSize.y+44)}));
    c.width /= scale;
    c.height /= scale;
    if (!game.gamepad) c.pointer = {game.pointer.x*c.width,game.pointer.y*c.height};
    const auto parcels = game.screen == Screen::Atlas ? game.city->lots.size() : 0;
    c.items.reserve(atlasScreen ? 3072+parcels : game.screen == Screen::Drive && game.hud ? 1536 : 128);
    switch (game.screen) {
        case Screen::Photo:
        case Screen::Drive: drive(c,game); break;
        case Screen::Pause: pauseMenu(c,game); break;
        case Screen::Handling: handlingMenu(c,game); break;
        case Screen::Time: timeMenu(c,game); break;
        case Screen::Garage: garage(c,game); break;
        case Screen::Routes:
        case Screen::Atlas: atlas(c,game,stacked); break;
    }
    c.width = width;
    c.height = height;
    c.pointer *= scale;
    c.mapOrigin *= scale;
    c.mapSize *= scale;
    c.mapScale *= scale;
    for (auto& button : c.buttons) {
        button.p *= scale;
        button.size *= scale;
    }
    for (Draw& item : c.items) {
        item.a *= scale;
        item.b *= scale;
        item.c *= scale;
        if (item.kind != Glyph::Triangle) item.size *= scale;
    }
    return c;
}
} // namespace night

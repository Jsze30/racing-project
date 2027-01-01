#include "NSBoat.h"
#include "NSMesh.h"
#include <cstring>
#include <map>
#include <tuple>

namespace night {
namespace {

constexpr float contactHeight = .42f;
constexpr float scrapeSlope = .062f;

// At either end of a bike the first painted surface is above the tire.
float scrapeHeight(const Spec& s, float x) {
    if (!s.bike) return contactHeight;
    return lerp(contactHeight,(x > 0 ? s.head : s.stop).z,
                smooth(.19f*s.wheelbase,.49f*s.wheelbase,std::abs(x)));
}

V3 bikeSocket(const Spec& s, V3 p) {
    V3 socket = p.x > 0 ? s.head : s.stop;
    socket.y = std::copysign(socket.y,p.y);
    return socket;
}

V3 localVector(const Frame& frame, V3 d) {
    return {dot(d,frame.x),dot(d,frame.y),dot(d,frame.z)};
}

// Sheet metal folds in sharp lines: an accordion across the blow, broken up by a second set at an angle.
V3 creases(V3 p, const Damage::Dent& d) {
    const auto wave = [](float x) { return 4*std::abs(x-std::floor(x+.5f))-1; }; // From -1 to 1, with corners.
    const float seed = 7.3f*d.center.x+11.9f*d.center.y;
    const float along = dot(d.inward,p.xy()), across = cross(d.inward,p.xy());
    const float bend = .9f*std::sin(5.1f*across+3.7f*p.z+seed)+.5f*std::sin(8.3f*p.z-6.7f*across+2*seed);
    const float first = wave(along/.40f+.22f*bend+seed);
    const float second = wave((.62f*across+.55f*along+.4f*p.z)/.36f+.16f*bend-seed);
    const float third = wave((.8f*p.z-.5f*across+.3f*along)/.31f+.12f*bend+.5f*seed);
    return V3{d.inward*(.55f*second+.45f*third)+right(d.inward)*(.45f*third),.75f*first+.45f*second};
}

// One continuous field for the outer skin, its returns, seals, lamps and hardware.
// Keep coincident panel edges together even when they have different materials.
V3 buckle(V3 p, const Spec& s, std::span<const Damage::Dent> dents, V2* finish=nullptr) {
    V3 shift{};
    const float h = p.z/s.height;
    for (const auto& d : dents) {
        const V2 r = p.xy()-d.center;
        // A wall caves in the whole width it touched, a post only its own. The radius still tells how wide that was.
        const float reach = cross(d.inward,r);
        const float flat = s.bike ? 0.f : std::max(0.f,(d.radius-.50f-.50f*d.depth/lerp(.28f,.60f,d.inward.x*d.inward.x))/.90f);
        const float beyond = std::copysign(std::max(0.f,std::abs(reach)-flat),reach);
        const float square = beyond*beyond+dot(d.inward,r)*dot(d.inward,r);
        if (square >= d.radius*d.radius) continue;
        const float t = 1-square/(d.radius*d.radius);
        const float weight = t*t;

        // Keep the radial bumper support used by fitShell on square hits.
        // A corner load travels down one rail and fades across the bonnet.
        const float side = std::abs(d.inward.y);
        const float corner = smooth(.17f,.43f,std::abs(d.center.y)/s.width)
                           * smooth(.24f,.44f,std::abs(d.center.x)/s.length);
        const float across = beyond/d.radius;
        const float along = dot(d.inward,r)/d.radius;
        const float focus = 1-.94f*corner*smooth(.39f,.84f,std::abs(across));
        const float depth = weight*focus*std::min(d.depth,.53f*d.radius);
        const float fold = smooth(.012f,.112f,d.depth);
        const float upper = smooth(.17f,.49f,h);

        // The fold runs back from the struck shoulder, with a crushed trough
        // ahead of the hinge and a smaller return where the skin straightens.
        const float skew = clamp(cross(d.inward,-d.center)/(.42f*s.width),-1.f,1.f);
        const float seam = along+(.10f-.28f*skew)*across+.15f*std::abs(across+.08f);
        const float hinge = seam-lerp(.30f,.21f,corner);
        const float ridge = smooth(.215f,0,std::abs(hinge));
        const float trough = smooth(.15f,0,std::abs(hinge+.19f));
        const float lip = smooth(.16f,0,std::abs(hinge-.26f+.16f*across));
        const float rise = .05f+(.47f+.07f*corner)*ridge-.14f*trough-.10f*lip;
        const float height = p.z-scrapeHeight(s,d.center.x)+scrapeSlope*across*d.radius;
        const float belt = smooth(.26f,0,std::abs(height));
        const float press = 1-.38f*side*(1-belt)-.10f*fold*ridge;
        shift += V3{d.inward*press,fold*(upper*rise*(1-.34f*side)-.038f*(1-belt))}*depth;
        if (!s.bike) shift += creases(p,d)*(weight*focus*smooth(.05f,.34f,d.depth)*(1-.45f*side)*std::min(.34f*d.depth,.085f));
        if (finish) {
            const float rub = smooth(.18f,0,std::abs(height));
            // Paint tears first at the kink, then along the two shoulders.
            const float split = smooth(.043f,0,std::abs(hinge));
            const float patch = smooth(.10f,0,std::abs(across+.08f))
                              + smooth(.12f,0,std::abs(std::abs(across)-.29f));
            finish->x = std::max(finish->x,weight*focus*d.scrape*rub);
            finish->y = std::max(finish->y,upper*split*(.23f+.77f*patch)*smooth(.07f,.31f,depth));
        }
    }
    if (len2(shift) == 0) return {};

    const float x = std::abs(p.x), y = std::abs(p.y);
    const float end = smooth(.31f*s.wheelbase,.68f*s.wheelbase,x);
    if (s.bike) {
        // Flex the outer fairing, fading back to the fixed lamp mounts.
        const float skin = smooth(.08f*s.width,.27f*s.width,y);
        shift *= .16f*lerp(skin,1.f,end)*smooth(.08f,.23f,len(p-bikeSocket(s,p)));
    } else {
        const float door = smooth(.26f*s.width,.46f*s.width,y)*smooth(.88f,.48f,h);
        // The ends give way, the cabin with its roof stays whole.
        shift *= lerp(.78f*door,lerp(1.f,.16f,smooth(.62f,.90f,h)),end);
    }
    // Reserve the suspension travel and the sweep of the steered shoulders.
    // The shell is cached between strikes, so it must clear later wheel poses.
    const float radius = p.x > 0 ? s.frontRadius : s.rearRadius;
    const float z = p.z-radius;
    const float radial = len(V2{x-.5f*s.wheelbase,z-clamp(z,-.09f,.085f)})-radius-(p.x > 0 ? .028f : 0.f);
    const float lateral = .5f*s.track-y-(p.x > 0 ? .29f : .18f);
    const float gap = len(V2{std::max(0.f,radial),std::max(0.f,lateral)});
    if (gap < .0001f) return {};
    const float arch = .88f*gap*gap/(gap+.14f);

    // Soft limit on accumulated crush. A second strike can deepen an existing
    // crease without folding all the overlapped panels into the same plane.
    const float limit = std::min(arch,s.bike ? .016f : lerp(.18f,.45f,end));
    const float ratio = len2(shift)/(limit*limit);
    return shift/std::sqrt(std::sqrt(1+ratio*ratio));
}

void breakLens(Mat& m, float broken) {
    m.glow *= 1-broken;
    m.rough = lerp(m.rough,.65f,broken);
    m.color = mixColor(m.color,0x20252b,.96f*broken);
}

// Fixed sockets and live brake/headlight inserts share the same four optical
// centers as the road beams. Leave every moving part at its authored pose.
void bikeLenses(Mesh& mesh, const Spec& s, const Damage& damage, const Frame* world) {
    const auto broken = [&](V3 lamp) {
        return V2{1-damage.transmission({lamp.x,-lamp.y}),1-damage.transmission(lamp.xy())};
    };
    const V2 head = broken(s.head), stop = broken(s.stop);
    if (len2(head)+len2(stop) == 0) return;
    for (auto& vertex : mesh.vertices) {
        Mat& m = vertex.mat;
        const bool litCore = m.surface == Surface::Plain && m.glow > 0;
        const bool lens = m.surface == Surface::Glass ||
                          (m.surface == Surface::Plain && m.rough <= .22f && m.metal < .6f);
        if (!litCore && (world || !lens)) continue;
        const V3 p = world ? localVector(*world,vertex.p-world->origin) : vertex.p;
        const V2 pair = p.x > 0 ? head : stop;
        const float loss = p.y < 0 ? pair.x : pair.y;
        // Running lights can wrap around the cheek. Keep the tinted cover
        // close to its socket so the windscreen above stays clear.
        const V3 offset = p-bikeSocket(s,p);
        const bool onLamp = litCore ? len2(offset) < .22f*.22f
                                    : std::abs(offset.x) < .075f && std::abs(offset.z) < .08f && std::abs(offset.y) < .13f;
        if (loss > 0 && onLamp) breakLens(m,loss);
    }
}

void abrade(Mat& m, V3 p, float crush, V2 finish, const Spec& s) {
    if (m.surface == Surface::Paint) {
        const float rubbed = finish.x;
        m.rough = lerp(m.rough,.78f,rubbed);
        m.metal *= 1-.55f*rubbed;
        m.color = mixColor(m.color,0x342f2c,.62f*rubbed);
        // Lacquer splits along the tensile side of a sharp fold.
        const float bare = finish.y*smooth(.035f,.13f,crush);
        m.color = mixColor(m.color,0xaba9a1,.78f*bare);
        m.metal = lerp(m.metal,.78f,bare);
        m.rough = lerp(m.rough,.39f,bare);
    } else if (m.surface == Surface::Glass || m.surface == Surface::Pane) {
        const float frost = smooth(.029f,.155f,crush);
        m.rough = lerp(m.rough,.42f,frost);
        m.color = mixColor(m.color,0x94adb1,.24f*frost);
    } else if (m.surface == Surface::Plain && m.glow > 0 && std::abs(p.x) > .51f*s.wheelbase) {
        breakLens(m,Damage::darkness(crush));
    }
}

// Clip a tapered stroke to a face in the projection plane. Interpolating back
// onto the actual triangle keeps each scratch on the bent skin across seams.
void imprint(Geo g, const std::array<V2,4>& stroke, Mat mat, V2 a, V2 b, V2 c,
             V3 origin, V3 ab, V3 ac) {
    const float area = cross(b-a,c-a);
    if (area < 1.e-9f) return;
    // Intersecting a quad with three half planes leaves at most seven corners.
    std::array<V2,7> points{}, clipped{};
    std::copy(stroke.begin(),stroke.end(),points.begin());
    int count = 4;
    V2 start = c;
    for (V2 end : {a,b,c}) {
        int n = 0;
        V2 previous = points[count-1];
        float before = cross(end-start,previous-start);
        for (int i=0; i<count; ++i) {
            const V2 p = points[i];
            const float after = cross(end-start,p-start);
            if ((before < 0 && after > 0) || (before > 0 && after < 0))
                clipped[n++] = lerp(previous,p,before/(before-after));
            if (after >= 0) clipped[n++] = p;
            previous = p;
            before = after;
        }
        if (n < 3) return;
        count = n;
        points = clipped;
        start = end;
    }
    const auto onFace = [&](V2 p) {
        return origin + ab*(cross(p-a,c-a)/area) + ac*(cross(b-a,p-a)/area);
    };
    for (int i=2; i<count; ++i)
        g.tri(onFace(points[0]),onFace(points[i-1]),onFace(points[i]),mat);
}

void scars(const Mesh& mesh, Geo out, const Spec& s, const Damage::Dent& dent, Surface surface, Rng rng) {
    const bool pane = surface == Surface::Glass || surface == Surface::Pane;
    const float severity = pane ? smooth(.105f,.29f,dent.depth)
                                : std::max(dent.scrape,smooth(.025f,.23f,dent.depth));
    if (severity < .04f) return;

    // Anchor a fracture to the nearest exposed pane. A severe end impact can
    // transmit stress to the foot of the windscreen beyond the bumper crush.
    const V3 target{dent.center+dent.inward*(.8f*dent.depth),pane ? .79f*s.height : scrapeHeight(s,dent.center.x)};
    const float reach = pane ? .40f+3.25f*dent.depth : std::min(.52f,dent.radius);
    const V3 outward = unit(V3{-dent.inward,pane ? .8f : .46f});
    float best = reach*reach;
    const Vertex* anchor = nullptr;
    for (const Vertex& v : mesh.vertices) {
        if (v.mat.surface != surface || v.n.z < -.24f) continue;
        if (s.bike && v.p.z > s.height) continue; // Painted helmet.
        if (pane && v.p.z < .61f*s.height) continue;
        const float facing = dot(v.n,outward);
        if (facing < .32f) continue;
        // Prefer the rolled outer skin over a closer grille return or panel lip.
        const float score = len2(v.p-target)+.066f*(1-facing);
        if (score >= best) continue;
        anchor = &v;
        best = score;
    }
    if (!anchor) return;

    const V3 n = unit(lerp(anchor->n,outward,.42f));
    const V3 u = unit(cross(Up,n),V3{right(-dent.inward),0});
    const V3 v = cross(n,u);
    // The tangent to the contact plane gives the scrape axis. A glancing
    // strike drags paint farther than a direct punch into a bumper.
    const float glance = dent.scrape*smooth(.36f,.04f,dent.depth);
    const float span = pane ? .095f+.29f*severity
                           : std::min(s.bike ? .28f : .63f,.66f*dent.radius)*(.38f+.62f*severity)*lerp(.68f,1.f,glance);
    // Keep the bright edges clear of the underlying scuff or fracture.
    std::vector<std::tuple<std::array<V2,4>,Mat,float>> strokes;
    const auto line = [&](V2 a, V2 b, float width, Mat mat, float lift=.0013f) {
        const V2 w = right(unit(b-a))*(width*.5f);
        strokes.emplace_back(std::array{a-w,b-.32f*w,b+.32f*w,a+w},mat,lift);
    };
    if (pane) {
        constexpr Mat edge{0xd2e3e7,.34f,.27f};
        constexpr Mat split{0x90aab6,.44f,.25f};
        const int rays = 7+int(6*severity);
        V2 last{};
        for (int i=0; i<rays; ++i) {
            const float angle = Tau*(i+rng.range(-.24f,.24f))/rays;
            const V2 tip = dir(angle)*(span*rng.range(.46f,1.f));
            const V2 knee = tip*rng.range(.21f,.47f)+right(tip)*rng.range(-.074f,.074f);
            line({},knee,.0085f,edge,.0021f);
            line(knee,tip,.0055f,split);
            if (i && rng.value() < .67f) line(knee,last,.0038f,split);
            else line(knee,knee+rotate(tip,.6f)*.31f,.0035f,edge,.0021f);
            last = knee;
        }
    } else {
        constexpr Mat scuff{0x242329,.83f,.08f};
        constexpr Mat bare = steel(0xc3c2b9,.42f);
        const V3 tangent{right(-dent.inward),scrapeSlope};
        const V2 along = unit(V2{dot(tangent,u),dot(tangent,v)},{1,0});
        const V2 across = right(along);
        const int rows = 2+int(6*severity);
        // A scratch bites in, is widest somewhere on its way and runs out to nothing.
        const auto sliver = [&](V2 a, V2 b, float width, Mat mat, float lift=.0013f) {
            const V2 w = right(unit(b-a))*(width*.5f), belly = lerp(a,b,rng.range(.12f,.62f));
            strokes.emplace_back(std::array{a,belly-w*rng.range(.45f,1.f),b,belly+w*rng.range(.45f,1.f)},mat,lift);
        };
        for (int i=0; i<rows; ++i) {
            const float row = i-.5f*(rows-1);
            const float y = row*.026f+rng.range(-.012f,.012f);
            const float width = rng.range(.012f,.050f)*(.24f+.76f*severity);
            const V2 offset = along*(span*rng.range(-1.f,-.10f))+across*y;
            const V2 end = along*(span*rng.range(.12f,1.f))+across*(y+.009f*row+rng.range(-.014f,.014f));
            sliver(offset,end,width,scuff);
            // A chipped leading edge breaks into thinner trails of bare metal.
            const V2 drag = end-offset;
            const V2 chip = offset+drag*rng.range(.01f,.16f)-across*(.22f*width);
            const V2 tip = chip+drag*rng.range(.17f,.42f);
            sliver(chip,tip,width*rng.range(.44f,.76f),bare,.0021f);
            for (int j=0; j<2; ++j) {
                const V2 nick = lerp(tip,end,.42f*j+rng.range(.03f,.23f))
                              + across*(width*rng.range(-.18f,.50f));
                sliver(nick,nick+drag*rng.range(.057f,.23f),width*rng.range(.16f,.40f),bare,.0021f);
            }
        }
    }

    const V3 center = anchor->p;
    const auto project = [&](V3 p) { return V2{dot(p-center,u),dot(p-center,v)}; };
    const auto& indices = mesh.indices;
    for (std::size_t i=0; i<indices.size(); i+=3) {
        const Vertex& first = mesh.vertices[indices[i]];
        if (first.mat.surface != surface || dot(first.n,n) < .46f) continue;
        if (s.bike && first.p.z > s.height) continue;
        const V3 p = first.p, q = mesh.vertices[indices[i+1]].p, r = mesh.vertices[indices[i+2]].p;
        if (std::abs(dot((p+q+r)/3.f-center,n)) > .11f) continue;
        const V2 a = project(p), b = project(q), c = project(r);
        const V2 lo{std::min({a.x,b.x,c.x}),std::min({a.y,b.y,c.y})};
        const V2 hi{std::max({a.x,b.x,c.x}),std::max({a.y,b.y,c.y})};
        if (lo.x > span || hi.x < -span || lo.y > span || hi.y < -span) continue;
        for (const auto& [stroke,mat,lift] : strokes) {
            if (std::max(stroke[0].x,stroke[1].x)+.04f < lo.x || std::min(stroke[0].x,stroke[1].x)-.04f > hi.x ||
                std::max(stroke[0].y,stroke[1].y)+.04f < lo.y || std::min(stroke[0].y,stroke[1].y)-.04f > hi.y) continue;
            imprint(out,stroke,mat,a,b,c,p+n*lift,q-p,r-p);
        }
    }
}

Vertex between(const Vertex& a, const Vertex& b, float t) {
    Vertex v = a;
    v.p = lerp(a.p,b.p,t);
    v.n = unit(lerp(a.n,b.n,t),a.n);
    v.uv = lerp(a.uv,b.uv,t);
    return v;
}

// Splits every face that crosses the plane, as long as it reaches into the region behind the other one.
void slice(Mesh& mesh, V3 axis, float at, V3 other, float limit) {
    const std::size_t count = mesh.indices.size();
    for (std::size_t i = 0; i < count; i += 3) {
        std::array<std::uint32_t,3> f{mesh.indices[i],mesh.indices[i+1],mesh.indices[i+2]};
        std::array<float,3> d{};
        bool inside = false;
        for (int k = 0; k < 3; ++k) {
            const V3 p = mesh.vertices[f[k]].p;
            d[k] = dot(p,axis)-at;
            inside |= dot(p,other) > limit;
        }
        if (!inside || std::max({d[0],d[1],d[2]}) < .002f || std::min({d[0],d[1],d[2]}) > -.002f) continue;
        // Turn it so that the first corner is alone on its side.
        while ((d[1] > 0) != (d[2] > 0)) {
            std::rotate(f.begin(),f.begin()+1,f.end());
            std::rotate(d.begin(),d.begin()+1,d.end());
        }
        const auto [a,b,c] = f;
        const auto ab = std::uint32_t(mesh.vertices.size()), ac = ab+1;
        const Vertex first = between(mesh.vertices[a],mesh.vertices[b],d[0]/(d[0]-d[1]));
        const Vertex second = between(mesh.vertices[a],mesh.vertices[c],d[0]/(d[0]-d[2]));
        mesh.vertices.push_back(first);
        mesh.vertices.push_back(second);
        mesh.indices[i] = a; mesh.indices[i+1] = ab; mesh.indices[i+2] = ac;
        mesh.indices.insert(mesh.indices.end(),{ab,b,c, ab,c,ac});
    }
}

// Moves the faces with this mark into a mesh of their own. Faces beyond the marks are later additions.
Mesh extract(Mesh& mesh, const std::vector<std::uint8_t>& marks, std::uint8_t mark) {
    Mesh part;
    std::vector<int> moved(mesh.vertices.size(),-1);
    std::size_t kept = 0;
    for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
        if (i/3 >= marks.size() || marks[i/3] != mark) {
            for (int k = 0; k < 3; ++k) mesh.indices[kept++] = mesh.indices[i+k];
            continue;
        }
        for (int k = 0; k < 3; ++k) {
            const auto index = mesh.indices[i+k];
            if (moved[index] < 0) {
                moved[index] = int(part.vertices.size());
                part.vertices.push_back(mesh.vertices[index]);
            }
            part.indices.push_back(std::uint32_t(moved[index]));
        }
    }
    mesh.indices.resize(kept);
    return part;
}

// Tips a part over about a point.
void tip(Mesh& part, V3 hinge, const Frame& turned) {
    for (auto& v : part.vertices) {
        const V3 d = v.p-hinge;
        v.p = hinge+turned.vector(d);
        v.n = turned.vector(v.n);
    }
}

// A door can be two triangles. Halve every long edge around a dent, decided by the edge alone, so that
// neighbours split alike and no gap opens between them.
void refine(Mesh& mesh, std::span<const Damage::Dent> dents, float fine) {
    constexpr std::size_t most = 60000; // Corners that this may add.
    const std::size_t room = mesh.indices.size()+most;
    const auto divide = [&](std::uint32_t i, std::uint32_t j) {
        const V3 a = mesh.vertices[i].p, b = mesh.vertices[j].p, middle = .5f*(a+b);
        const float size = len2(b-a);
        if (size < fine*fine) return false;
        return std::any_of(dents.begin(),dents.end(),[&](const Damage::Dent& d) {
            if (d.depth < .02f) return false;
            // A long edge can cross the dent far from its own middle.
            const V2 line = (b-a).xy();
            const float t = clamp(dot(d.center-a.xy(),line)/std::max(1.e-6f,len2(line)),0,1);
            const float gap = std::min(len2(a.xy()+line*t-d.center),len2(middle.xy()-d.center));
            return gap < .81f*d.radius*d.radius && size > fine*fine*(1+6*gap/(d.radius*d.radius));
        });
    };
    std::vector<std::uint32_t> next;
    for (int pass = 0; pass < 6; ++pass) {
        next.clear();
        next.reserve(mesh.indices.size());
        std::map<std::pair<std::uint32_t,std::uint32_t>,std::uint32_t> middles;
        const auto half = [&](std::uint32_t i, std::uint32_t j) {
            const auto [it,fresh] = middles.try_emplace(std::minmax(i,j),std::uint32_t(mesh.vertices.size()));
            if (fresh) {
                const Vertex v = between(mesh.vertices[i],mesh.vertices[j],.5f);
                mesh.vertices.push_back(v);
            }
            return it->second;
        };
        for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
            std::array<std::uint32_t,3> f{mesh.indices[i],mesh.indices[i+1],mesh.indices[i+2]};
            std::array<bool,3> cut{};
            if (next.size()+mesh.indices.size()-i < room) for (int k = 0; k < 3; ++k) cut[k] = divide(f[k],f[(k+1)%3]);
            const int cuts = cut[0]+cut[1]+cut[2];
            if (!cuts) { next.insert(next.end(),f.begin(),f.end()); continue; }
            // Turn it so that the first edge is cut, and with two cuts the last one is whole.
            while (!cut[0] || (cuts == 2 && cut[2])) {
                std::rotate(f.begin(),f.begin()+1,f.end());
                std::rotate(cut.begin(),cut.begin()+1,cut.end());
            }
            const auto [a,b,c] = f;
            const auto ab = half(a,b);
            if (cuts == 1) next.insert(next.end(),{a,ab,c, ab,b,c});
            else if (const auto bc = half(b,c); cuts == 2) next.insert(next.end(),{a,ab,c, ab,bc,c, ab,b,bc});
            else {
                const auto ca = half(c,a);
                next.insert(next.end(),{a,ab,ca, ab,b,bc, ca,bc,c, ab,bc,ca});
            }
        }
        const bool done = next.size() == mesh.indices.size();
        mesh.indices.swap(next);
        if (done) break;
    }
}

// Tempered side and rear windows crumble as a whole. What is left is the dark cabin and a few teeth in the seal.
void shatter(Mesh& mesh, const Spec& s, std::span<const Damage::Dent> dents) {
    if (std::none_of(dents.begin(),dents.end(),[](const auto& d) { return d.depth > Damage::WindowDepth; })) return;
    struct Pane { int parent; float near = 1; };
    std::vector<Pane> panes;
    std::vector<std::size_t> faces; // Where each one starts.
    std::map<std::array<int,4>,int> welded;
    std::vector<int> owner(mesh.vertices.size(),-1);
    const auto root = [&](int i) {
        while (panes[i].parent != i) i = panes[i].parent = panes[panes[i].parent].parent;
        return i;
    };
    for (std::size_t i=0; i<mesh.indices.size(); i+=3) {
        const std::array face{mesh.indices[i],mesh.indices[i+1],mesh.indices[i+2]};
        const Vertex& first = mesh.vertices[face[0]];
        if ((first.mat.surface != Surface::Glass && first.mat.surface != Surface::Pane) || first.p.z < .5f*s.height || first.n.x > .34f || first.n.z > .86f) continue;
        const int side = first.n.x < -.5f ? 0 : first.n.y < 0 ? -1 : 1;
        int joined = -1;
        for (const auto index : face) {
            const V3 p = mesh.vertices[index].p;
            const auto [it,fresh] = welded.try_emplace({int(std::round(p.x*500)),int(std::round(p.y*500)),int(std::round(p.z*500)),side},int(panes.size()));
            if (fresh) {
                float near = 1;
                for (const auto& d : dents) if (d.depth > Damage::WindowDepth)
                    near = std::min(near,len(p.xy()-d.center-d.inward*d.depth)-.25f-1.3f*d.depth);
                panes.push_back({it->second,near});
            }
            owner[index] = it->second;
            const int mine = root(it->second);
            if (joined < 0) joined = mine;
            else if (mine != root(joined)) {
                panes[root(joined)].near = std::min(panes[root(joined)].near,panes[mine].near);
                panes[mine].parent = root(joined);
            }
        }
        faces.push_back(i);
    }
    const auto gone = [&](std::uint32_t index) { return panes[root(owner[index])].near < 0; };
    std::erase_if(faces,[&](std::size_t face) { return !gone(mesh.indices[face]); });
    if (faces.empty()) return;
    std::map<std::pair<int,int>,int> edges;
    const auto edgeOf = [&](std::size_t face, int i) { return std::minmax({owner[mesh.indices[face+i]],owner[mesh.indices[face+(i+1)%3]]}); };
    for (const auto face : faces) for (int i=0; i<3; ++i) ++edges[edgeOf(face,i)];
    Mesh teeth;
    Rng rng{mixBits(std::uint32_t(faces.size()))};
    for (const auto face : faces) for (int i=0; i<3; ++i) {
        if (edges[edgeOf(face,i)] != 1) continue;
        const auto corner = [&](int k) { return mesh.vertices[mesh.indices[face+k%3]].p; };
        const V3 a = corner(i), b = corner(i+1), c = corner(i+2);
        const float edge = len(b-a);
        if (edge < .004f) continue;
        const V3 along = (b-a)/edge, inside = unit(c-a-along*dot(c-a,along));
        for (float at = 0; at < edge;) {
            const float wide = std::min(rng.range(.02f,.07f),edge-at);
            Geo{teeth}.tri(a+along*at,a+along*(at+wide),a+along*(at+wide*rng.value())+inside*(rng.value()*rng.value()*rng.value()*.10f+.003f),{0x5d7479,.2f,.4f,0,Surface::Glass});
            at += wide;
        }
    }
    // The windshield next to it can share corners with a burst pane, and a face takes only one kind of surface.
    // Behind a clear one there is a cabin to look into.
    std::vector<int> sunk(mesh.vertices.size(),-1);
    for (const auto face : faces) if (mesh.vertices[mesh.indices[face]].mat.surface == Surface::Pane) mesh.indices[face+1] = mesh.indices[face+2] = mesh.indices[face];
    else for (int i=0; i<3; ++i) {
        auto& index = mesh.indices[face+i];
        if (sunk[index] < 0) {
            sunk[index] = int(mesh.vertices.size());
            Vertex v = mesh.vertices[index];
            v.p -= v.n*.02f;
            v.mat = {0x050607,.97f};
            mesh.vertices.push_back(v);
        }
        index = std::uint32_t(sunk[index]);
    }
    mesh.append(teeth);
}

// What a fire leaves: windows and plates gone, every lamp dead and soot over all of it. Pale ash lies on top,
// and where it burned hottest the paint flaked off down to dull metal that already rusts.
void scorch(Mesh& mesh, const Spec& s, const Damage& damage, const Frame* world) {
    const Frame frame = world ? *world : Frame{};
    std::size_t kept = 0;
    for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
        const Surface surface = mesh.vertices[mesh.indices[i]].mat.surface;
        if (surface == Surface::Pane || surface == Surface::Letters || surface == Surface::Display) continue;
        for (int k = 0; k < 3; ++k) mesh.indices[kept++] = mesh.indices[i+k];
    }
    mesh.indices.resize(kept);
    const auto noise = [&](V3 p) {
        // Four turned waves, each bent by the last, leave no pattern to see.
        float sum = 0, bend = 5*s.length;
        for (float scale = 5.1f, part = .42f; part > .08f; scale *= 1.9f, part *= .62f) {
            p = {.8f*p.x-.6f*p.y,.48f*p.x+.64f*p.y-.6f*p.z,.36f*p.x+.48f*p.y+.8f*p.z};
            bend = std::sin(scale*p.x+1.9f*bend)+std::sin(scale*p.y-1.3f*bend);
            sum += .5f*part*bend;
        }
        return sum;
    };
    for (auto& v : mesh.vertices) {
        const V3 p = localVector(frame,v.p-frame.origin), n = localVector(frame,v.n);
        const float up = std::max(0.f,n.z), grain = noise(p);
        const float hot = smooth(.40f*s.length,.05f*s.length,std::abs(p.x-damage.heatEnd*.30f*s.length));
        const float bare = v.mat.surface == Surface::Paint ? smooth(.27f,.43f,grain+.20f*up*hot+.10f*hot) : 0.f;
        const RGB soot = mixColor(0x0b0a0a,0x2b2927,sat(.08f+(.30f+.45f*up)*smooth(-.35f,.35f,grain)));
        const RGB metal = mixColor(0x5a5652,0x432d22,smooth(-.3f,.5f,noise(p*.6f+V3{3,1,2})));
        v.mat = {mixColor(soot,metal,bare),lerp(.96f,.70f,bare),.35f*bare};
    }
}

void crumple(Mesh& mesh, const Spec& s, const Damage& damage, const Frame* world, LooseParts* off, float fine) {
    if (mesh.vertices.empty()) return;
    if (s.bike) {
        bikeLenses(mesh,s,damage,world);
        if (world) return;
    }
    decltype(damage.dents) active{};
    std::size_t count = 0;
    for (const auto& dent : damage.dents)
        if (dent.depth > 0 && dent.radius > 0) active[count++] = dent;
    if (!count) return;
    const std::span<const Damage::Dent> dents{active.data(),count};
    // An outside mirror snaps off when its flank is hit.
    if (off && !s.bike) for (float side : {-1.f,1.f}) {
        if (std::none_of(dents.begin(),dents.end(),[&](const auto& d) { return d.depth > .06f && d.center.y*side > .3f*s.width && std::abs(d.center.x) < .38f*s.length; })) continue;
        std::size_t kept = 0;
        for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
            const bool gone = std::all_of(&mesh.indices[i],&mesh.indices[i]+3,[&](std::uint32_t index) {
                const V3 p = mesh.vertices[index].p;
                return p.y*side > .5f*s.width+.004f && p.z > .5f*s.height && p.x > 0 && p.x < .25f*s.length;
            });
            if (!gone) for (int k = 0; k < 3; ++k) mesh.indices[kept++] = mesh.indices[i+k];
        }
        mesh.indices.resize(kept);
    }
    if (!world && !s.bike) refine(mesh,dents,fine);

    // Cut the bumpers along lines on the clean car, before those bend.
    if (off && !(*off)[Damage::Hood].empty()) crumple((*off)[Damage::Hood],s,damage,nullptr,nullptr,fine);
    const auto torn = [&](int part) { return !s.bike && (damage.detached(part) || damage.loose[part].hang != 0); };
    const auto onBumper = [&](V3 p) {
        const int part = p.x > 0 ? Damage::Nose : Damage::Tail;
        const V2 edge = Damage::bumperEdge(s,part);
        return torn(part) && std::abs(p.x) > edge.x && p.z < edge.y ? part : 0;
    };
    // A hit from behind bends the lock of the trunk or the engine cover, and the lid springs up.
    const V2 deck{-.5f*s.wheelbase-.02f,s.stop.z+.08f};
    const float deckHalf = .37f*s.width;
    bool sprung = off && !s.bike && std::any_of(dents.begin(),dents.end(),[&](const auto& d) { return d.center.x < -.32f*s.length && d.inward.x > .46f && d.depth > .15f; });
    // The roof of a van or a hatchback reaches that far back, and its door stays shut.
    if (sprung) for (const auto& v : mesh.vertices) if (v.p.x < deck.x-.25f && v.p.z > .9f*s.height && std::abs(v.p.y) < .2f*s.width && v.mat.surface == Surface::Paint) sprung = false;
    // Where the deck dips below the cut or leaves the engine open, only the tips of its shoulders would spring up.
    const float tail = -.5f*s.length+.16f;
    if (sprung) {
        constexpr int cells = 16;
        std::array<bool,cells*cells> closed{};
        for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
            const V3 a = mesh.vertices[mesh.indices[i]].p, b = mesh.vertices[mesh.indices[i+1]].p, c = mesh.vertices[mesh.indices[i+2]].p;
            const float area = cross((b-a).xy(),(c-a).xy());
            if (std::max({a.z,b.z,c.z}) < deck.y || std::min({a.x,b.x,c.x}) > deck.x || std::abs(area) < 1.e-8f) continue;
            for (int k = 0; k < cells*cells; ++k) {
                const V2 p{lerp(tail,deck.x,(float(k/cells)+.5f)/cells),lerp(-deckHalf,deckHalf,(float(k%cells)+.5f)/cells)};
                const float u = cross((b-a).xy(),p-a.xy())/area, v = cross(p-a.xy(),(c-a).xy())/area;
                closed[k] |= u >= 0 && v >= 0 && u+v <= 1 && a.z+v*(b.z-a.z)+u*(c.z-a.z) > deck.y;
            }
        }
        sprung = std::ranges::count(closed,true) > 7*cells*cells/8;
    }
    constexpr std::uint8_t Lid = Damage::Parts, Door = Lid+1; // And the right door after that.
    // A hard blow to the flank springs the front door. It runs back from the wheel arch and up to the window.
    const V2 jambs{.5f*s.wheelbase-s.frontRadius-1.16f,.5f*s.wheelbase-s.frontRadius-.11f}, heights{.26f*s.height,.62f*s.height};
    std::array<bool,2> ajar{};
    if (off && !s.bike) for (const auto& d : dents)
        if (d.depth > .15f && std::abs(d.inward.y) > .7f && std::abs(d.center.x) < .32f*s.length) ajar[d.center.y > 0] = true;
    // A cargo box right behind the cab holds the doors of a truck.
    if (ajar[0] || ajar[1]) for (const auto& v : mesh.vertices)
        if (v.mat.surface == Surface::Paint && v.p.z > .9f*s.height && v.p.x > jambs.x && v.p.x < jambs.y && std::abs(v.p.y) > .48f*s.width) ajar = {};
    std::vector<std::uint8_t> marks;
    std::array<std::array<float,9>,2> brink{}; // How high the opening under the lid ends on both sides, from the tail to the hinge.
    const float bay = (deck.x-tail)/(brink[0].size()-1);
    if (sprung) {
        slice(mesh,-V3{1,0,0},-deck.x,Up,deck.y);
        slice(mesh,Up,deck.y,-V3{1,0,0},-deck.x);
        for (float side : {-1.f,1.f}) slice(mesh,V3{0,side,0},deckHalf,Up,deck.y);
    }
    for (int i = 0; i < 2; ++i) if (ajar[i]) {
        const V3 side{0,i ? 1.f : -1.f,0};
        for (float x : {jambs.x,jambs.y}) slice(mesh,{1,0,0},x,side,.33f*s.width);
        for (float z : {heights.x,heights.y}) slice(mesh,Up,z,side,.33f*s.width);
    }
    if (off && (sprung || ajar[0] || ajar[1] || torn(Damage::Nose) || torn(Damage::Tail))) {
        for (int part : {Damage::Nose,Damage::Tail}) {
            if (!torn(part)) continue;
            const V2 edge = Damage::bumperEdge(s,part);
            const V3 out{part == Damage::Nose ? 1.f : -1.f,0,0};
            slice(mesh,out,edge.x,-Up,-edge.y);
            slice(mesh,Up,edge.y,out,edge.x);
        }
        marks.resize(mesh.indices.size()/3);
        for (std::size_t i = 0; i < marks.size(); ++i) {
            const V3 middle = (mesh.vertices[mesh.indices[3*i]].p+mesh.vertices[mesh.indices[3*i+1]].p+mesh.vertices[mesh.indices[3*i+2]].p)/3.f;
            if (ajar[middle.y > 0] && std::abs(middle.y) > .33f*s.width && middle.x > jambs.x && middle.x < jambs.y && middle.z > heights.x && middle.z < heights.y)
                marks[i] = std::uint8_t(Door+(middle.y > 0));
            else marks[i] = sprung && middle.x < deck.x && middle.z > deck.y && std::abs(middle.y) < deckHalf ? Lid : std::uint8_t(onBumper(middle));
            if (marks[i] == Lid) for (int k = 0; k < 3; ++k) {
                const Vertex& v = mesh.vertices[mesh.indices[3*i+k]];
                if (std::abs(v.p.y) < deckHalf-.03f || v.mat.surface != Surface::Paint) continue;
                float& top = brink[v.p.y > 0][std::size_t(clamp((v.p.x-tail)/bay+.5f,0,float(brink[0].size()-1)))];
                top = top == 0 ? v.p.z-.006f : std::min(top,v.p.z-.006f); // A wing stands above the lid.
            }
        }
    }
    const Frame frame = world ? *world : Frame{};

    // The enamel is a few broad faces, but each letter has its own corners.
    // Fit one plane across the plate so its ink cannot sink into the backing.
    V3 plate{}, normal{}, center{}, slope{};
    int samples = 0;
    if (!world && !s.bike && std::any_of(dents.begin(),dents.end(),[](const auto& d) { return d.center.x < 0; })) {
        for (const auto& v : mesh.vertices) {
            if (v.mat.surface != Surface::Letters || v.mat.glow <= 1 || v.p.x >= 0) continue;
            plate += v.p;
            normal = v.n;
            ++samples;
        }
        if (samples) {
            plate = plate/float(samples);
            plate.y = 0;
            const V3 left = buckle(plate-V3{0,.20f,0},s,dents);
            const V3 rightEdge = buckle(plate+V3{0,.20f,0},s,dents);
            center = .5f*(left+rightEdge);
            slope = (rightEdge-left)/.40f;
        }
    }
    const auto bend = [&](V3 p,V2* finish=nullptr) {
        const V3 d = buckle(p,s,dents,finish);
        if (!samples || std::abs(p.y) >= .36f || std::abs(p.x-plate.x) >= .20f) return d;
        const float weight = smooth(.11f,.012f,std::abs(dot(p-plate,normal)))
                           * smooth(.36f,.24f,std::abs(p.y))*smooth(.17f,.094f,std::abs(p.z-plate.z));
        return lerp(d,center+slope*p.y,weight);
    };
    // Live hardware comes in every picture, nearly always at its old place on the car. Work it out again only for a new dent.
    struct Bent { V3 p{1.e9f,0,0}, n{}, delta{}, turned{}; V2 finish{}; };
    static thread_local std::vector<Bent> kept;
    static thread_local decltype(active) keptFor{};
    static thread_local const Spec* keptOn = nullptr;
    if (world) {
        if (keptOn != &s || std::memcmp(&keptFor,&active,sizeof active)) kept.clear();
        keptOn = &s;
        keptFor = active;
        kept.resize(mesh.vertices.size());
    }
    for (auto& vertex : mesh.vertices) {
        // The rider shares the body mesh. Only the fairing takes a dent.
        if (s.bike && (vertex.mat.surface != Surface::Paint || vertex.p.z > s.height)) continue;
        const V3 p = localVector(frame,vertex.p-frame.origin);
        // Live hardware also contains brake calipers and can include the driver.
        // Only the rear aero and the outboard lamp assemblies belong to the shell.
        if (world && std::abs(p.x) < .5f*s.wheelbase+.30f && !(p.x < -1.4f && p.z > .68f)) continue;
        if (!off && vertex.mat.glow > 0 && onBumper(p)) {
            vertex.p = frame.origin; // A lamp in a bumper that is gone.
            continue;
        }
        const V3 n = localVector(frame,vertex.n);
        Bent fresh;
        Bent& bent = world ? kept[&vertex-mesh.vertices.data()] : fresh;
        if (len2(p-bent.p) > 1.e-6f || len2(n-bent.n) > 1.e-6f) {
            bent = {p,n,{},n,{}};
            bent.delta = bend(p,vertex.mat.surface == Surface::Paint ? &bent.finish : nullptr);
            // Transport each authored normal by the two local surface derivatives.
            // This retains smooth panel shading and the hard splits at folded lips.
            const V3 u = unit(cross(std::abs(n.z) < .9f ? Up : V3{1,0,0},n));
            const auto tangent = [&](V3 axis) {
                const V3 step = .003f*axis;
                return step+bend(p+step)-bent.delta;
            };
            if (len2(bent.delta) > 0) bent.turned = unit(cross(tangent(u),tangent(cross(n,u))),n);
        }
        const float crush = len(bent.delta);
        if (crush == 0 && bent.finish.x == 0) continue;
        abrade(vertex.mat,p,crush,bent.finish,s);
        if (crush == 0) continue;
        vertex.p += frame.vector(bent.delta);
        vertex.n = frame.vector(bent.turned);
    }
    if (world) return;
    if (!s.bike) shatter(mesh,s,dents);
    constexpr Mat black{0x1c1f23,.86f}, pressed{0x2a2e33,.7f,.2f}, cast = steel(0x7b8186,.5f), cable{0xc4662a,.5f};
    // The back of a panel that stands open.
    const auto lined = [&](Mesh& panel) {
        Mesh back;
        for (std::size_t i = 0; i < panel.indices.size(); i += 3) {
            const auto corner = [&](int k) { const Vertex& v = panel.vertices[panel.indices[i+k]]; return v.p-.012f*v.n; };
            Geo{back}.tri(corner(0),corner(2),corner(1),black);
        }
        panel.append(back);
    };
    const auto scratch = [&](Mesh& skin) {
        Mesh strokes;
        for (std::size_t i=0; i<count; ++i) {
            const Rng rng{mixBits(0x78bd9201u+static_cast<std::uint32_t>(i))};
            scars(skin,{strokes},s,dents[i],Surface::Paint,rng);
            if (!s.bike) for (Surface pane : {Surface::Glass,Surface::Pane}) scars(skin,{strokes},s,dents[i],pane,rng);
        }
        if (!strokes.empty()) skin.append(strokes);
    };
    if (!marks.empty()) for (int part : {Damage::Tail,Damage::Nose}) {
        if (!torn(part)) continue;
        Mesh bumper = extract(mesh,marks,std::uint8_t(part));
        std::erase(marks,std::uint8_t(part));
        scratch(bumper);
        const float front = part == Damage::Nose ? 1.f : -1.f, hang = damage.loose[part].hang;
        const V2 edge = Damage::bumperEdge(s,part);
        // What the bumper covered: the beam on its two horns, the liners of the wheel arches, and the radiator, or the
        // silencer or the drive unit before the back of the trunk.
        Mesh inside;
        Geo g{inside};
        const float back = front*(edge.x+.03f), beam = front*(.5f*s.length-.27f), middle = .5f*edge.y+.04f;
        g.box({back,0,.5f*edge.y+.06f},{.05f,.76f*s.width,edge.y-.16f},black);
        g.box({beam,0,middle},{.07f,.62f*s.width,.11f},steel(0x6b7075,.5f));
        for (float y : {-.27f*s.width,.27f*s.width}) g.box({.5f*(back+beam),y,middle},{std::abs(beam-back),.08f,.09f},steel(0x4a4e52,.6f));
        for (float y : {-.39f*s.width,.39f*s.width}) g.box({lerp(back,beam,.3f),y,.5f*edge.y+.11f},{.6f*std::abs(beam-back),.02f,edge.y-.32f},black);
        if (part == Damage::Nose) {
            for (int i = 0; i < 9; ++i) g.box({back+front*.032f,0,lerp(.17f,edge.y-.06f,(i+.5f)/9)},{.012f,.56f*s.width,.012f},{0x3b4045,.55f,.5f});
            for (float y : {-.29f*s.width,.29f*s.width}) g.box({back+front*.04f,y,.5f*edge.y+.06f},{.05f,.03f*s.width,edge.y-.20f},cast);
        } else {
            for (int i = -3; i <= 3; ++i) g.box({back+front*.032f,.105f*i*s.width,.5f*edge.y+.06f},{.02f,.022f,edge.y-.22f},pressed);
            const float x = lerp(back,beam,.42f), low = middle-.17f;
            if (s.electric) {
                g.box({x,0,middle-.05f},{.6f*std::abs(beam-back),.34f*s.width,.24f},cast);
                for (int i = -4; i <= 4; ++i) g.box({x+front*.31f*std::abs(beam-back),.035f*i*s.width,middle-.05f},{.02f,.010f,.20f},cast);
                for (float y : {-.2f*s.width,.2f*s.width}) g.tube({back,y,middle+.10f},{x,.7f*y,middle+.04f},.016f,cable,8);
            } else {
                const Mat pipe = steel(0x9a8672,.4f);
                g.cone({x,-.24f*s.width,low},{x,.24f*s.width,low},.10f,.10f,pipe,16);
                for (float y : {-.13f*s.width,.13f*s.width}) {
                    g.box({x,y,low},{.215f,.025f,.215f},pressed);
                    g.tube({back,1.2f*y,low+.05f},{x,1.2f*y,low+.02f},.034f,pipe,8);
                    if (s.outlet > 0) g.tube({x,y,low+.03f},{beam+front*.09f,std::copysign(s.tailpipe.y,y),s.tailpipe.z},.8f*s.outlet,pipe,10);
                }
            }
        }
        refine(inside,dents,fine);
        for (auto& v : inside.vertices) v.p += bend(v.p);
        mesh.append(inside);
        if (damage.detached(part)) {
            (*off)[part] = std::move(bumper);
            continue;
        }
        // One end still holds. The other one drops to the road and swings out.
        const float side = std::copysign(1.f,hang);
        float low = 1;
        for (const auto& v : bumper.vertices) low = std::min(low,v.p.z);
        const V3 across = unit(V3{front*side*.17f,1,-side*std::max(.03f,(low-.02f)/(.9f*s.width))});
        const V3 ahead = unit(cross(across,Up));
        tip(bumper,{front*edge.x,-side*.45f*s.width,edge.y},{{},ahead,across,cross(ahead,across)});
        mesh.append(bumper);
    }
    for (int i = 0; i < 2; ++i) if (ajar[i]) {
        const auto mark = std::uint8_t(Door+i);
        Mesh door = extract(mesh,marks,mark);
        std::erase(marks,mark);
        scratch(door);
        if (door.empty()) continue;
        lined(door);
        const float side = i ? 1.f : -1.f;
        V3 hinge = door.vertices.front().p;
        for (const auto& v : door.vertices) if (v.p.x > hinge.x) hinge = v.p;
        // The dark cabin behind it, and its own lining.
        Mesh hole;
        Geo{hole}.box({.5f*(jambs.x+jambs.y),side*.31f*s.width,.5f*(heights.x+heights.y)},{jambs.y-jambs.x+.06f,.04f,heights.y-heights.x+.06f},{0x0b0c0e,.9f});
        refine(hole,dents,fine);
        for (auto& v : hole.vertices) v.p += bend(v.p);
        mesh.append(hole);
        tip(door,hinge,pose({},side*-.30f));
        mesh.append(door);
    }
    if (sprung) {
        Mesh cover = extract(mesh,marks,Lid);
        std::erase(marks,Lid);
        scratch(cover);
        lined(cover);
        V3 hinge{deck.x,0,deck.y};
        for (const auto& v : cover.vertices) if (v.p.x > deck.x-.12f && std::abs(v.p.y) < .2f*s.width) hinge.z = std::max(hinge.z,v.p.z);
        // Below the lid: a ribbed floor with the engine under its struts, the drive unit, or the spare wheel if the engine is in front.
        Mesh trunk;
        Geo g{trunk};
        constexpr Mat floor{0x3b4045,.8f};
        g.box({.5f*(deck.x+tail),0,deck.y-.05f},{deck.x-tail,2*deckHalf,.06f},floor);
        for (int i = -4; i <= 4; ++i) g.box({.5f*(deck.x+tail),.21f*i*deckHalf,deck.y-.015f},{.9f*(deck.x-tail),.03f,.012f},pressed);
        const float x = deck.x-.38f, z = deck.y;
        if (s.electric) {
            g.box({x,0,z+.02f},{.40f,.52f,.08f},cast);
            for (int i = -3; i <= 3; ++i) g.box({x,.07f*i,z+.065f},{.34f,.018f,.012f},cast);
            for (float y : {-.12f,.12f}) g.tube({x-.19f,y,z+.03f},{tail+.08f,2.6f*y,z+.01f},.018f,cable,8);
        } else if (s.frontWeight >= .5f) {
            g.cone({x,0,z-.02f},{x,0,z+.07f},.30f,.29f,black,28);
            g.cone({x,0,z-.02f},{x,0,z+.075f},.19f,.18f,cast,24);
            g.cone({x,0,z-.02f},{x,0,z+.085f},.05f,.05f,pressed,12);
        } else {
            g.box({x,0,z+.035f},{.44f,.15f,.11f},pressed);
            for (float side : {-1.f,1.f}) {
                g.box({x,side*.23f,z+.02f},{.50f,.13f,.09f},cast);
                for (int i = 0; i < 4; ++i) g.tube({x+.11f*(i-1.5f),side*.05f,z+.09f},{x+.11f*(i-1.5f),side*.20f,z+.06f},.022f,cast,8);
                g.tube({deck.x-.05f,side*.85f*deckHalf,z+.03f},{tail+.08f,side*.12f*deckHalf,z+.12f},.018f,steel(0x9aa0a5,.4f),8);
            }
        }
        for (int side = 0; side < 2; ++side) {
            // Without its walls one would look out through the back of the fenders.
            auto& tops = brink[side];
            for (std::size_t k = 1; k < tops.size(); ++k) if (tops[k] == 0) tops[k] = tops[k-1];
            for (std::size_t k = tops.size()-1; k-- > 0;) if (tops[k] == 0) tops[k] = tops[k+1];
            for (std::size_t k = 1; k < tops.size(); ++k) {
                const float y = side ? deckHalf : -deckHalf, a = tail+bay*(k-1), b = tail+bay*k, low = deck.y-.03f;
                const V3 p{a,y,low}, q{b,y,low}, u{b,y,std::max(low,tops[k])}, v{a,y,std::max(low,tops[k-1])};
                if (side) g.quad(p,q,u,v,pressed); else g.quad(q,p,v,u,pressed);
            }
        }
        const float sill = std::min({hinge.z,brink[0].back(),brink[1].back()})-.01f;
        if (sill > z) g.box({deck.x+.02f,0,.5f*(z+sill)},{.03f,1.9f*deckHalf,sill-z},pressed);
        refine(trunk,dents,fine);
        for (auto& v : trunk.vertices) v.p += bend(v.p);
        mesh.append(trunk);
        tip(cover,hinge,pose({},0,-.38f));
        mesh.append(cover);
    }
    if (off && !damage.detached() && damage.loose[Damage::Hood].hang != 0 && !(*off)[Damage::Hood].empty()) {
        // The lock has let go: the lid stands ajar on its hinges below the windshield.
        Mesh& lid = (*off)[Damage::Hood];
        V3 hinge = lid.vertices.front().p;
        for (const auto& v : lid.vertices) if (v.p.x < hinge.x) hinge = v.p;
        hinge.y = 0;
        tip(lid,hinge,pose({},0,.30f));
        mesh.append(lid);
        lid = {};
    }
    scratch(mesh);
    // Where a wheel is gone, the car stands on its brake disc. A loose panel has none.
    if (off) for (int i = 0; i < 4; ++i) {
        if (!damage.detached(Damage::Corner+i)) continue;
        const V3 hub = Damage::pivot(s,Damage::Corner+i), axle{0,i%2 ? 1.f : -1.f,0};
        const float radius = everyday(s.model) ? s.brakeDiscRadius(i<2) : .55f*hub.z;
        Geo g{mesh};
        g.cone(hub-.05f*axle,hub,radius,radius,steel(0x8c8781,.42f),20);
        g.cone(hub,hub+.05f*axle,.075f,.06f,steel(0x3a3836,.6f),12);
    }
}

} // namespace

void deform(Mesh& mesh, const Vehicle& car, bool worldSpace) {
    const Frame frame = worldSpace ? car.body() : Frame{};
    deform(mesh,spec(car.model),car.damage,worldSpace ? &frame : nullptr);
}

void deform(Mesh& mesh, const Spec& s, const Damage& damage, const Frame* world, LooseParts* off, float fine) {
    crumple(mesh,s,damage,world,off,fine);
    if (!damage.exploded()) return;
    scorch(mesh,s,damage,world);
    if (off) for (Mesh& part : *off) scorch(part,s,damage,nullptr);
}

// A hull caves in up to her rail, which rises toward the stem. Where it has gone in as far as it can, it is open, and dark behind.
void deform(Mesh& hull, const Hull& h, const Damage& damage) {
    std::vector<Damage::Dent> dents;
    for (const auto& dent : damage.dents) if (dent.radius > 0) dents.push_back(dent);
    if (dents.empty()) return;
    refine(hull,dents,.17f);
    const float side = std::max(.5f,.28f*std::min(h.height,.5f*(h.bow+h.stern)));
    const float stem = std::max(side,.2f+std::ranges::max(hull.vertices,{},[](const auto& v) { return v.p.x; }).p.z);
    const auto weight = [&](V3 p, const Damage::Dent& d) {
        const float t = std::max(0.f,1-len2(p.xy()-d.center)/(d.radius*d.radius));
        const float rail = lerp(side,stem,smooth(.2f,.8f,p.x/h.bow));
        return t*t*smooth(rail+.5f*d.radius,.7f*rail,p.z);
    };
    const auto bent = [&](V3 p) {
        V3 shift{};
        for (const auto& d : dents) if (const float w = weight(p,d); w > 0) shift += V3{d.inward*(w*d.depth),0}+creases(p,d)*(w*std::min(.3f*d.depth,.09f));
        return p+shift;
    };
    for (auto& v : hull.vertices) {
        float rub = 0, open = 0;
        for (const auto& d : dents) {
            const float w = weight(v.p,d);
            rub = std::max(rub,sat(1.5f*w)*d.scrape);
            open = std::max(open,smooth(.60f,.72f,w*d.depth/h.give()));
        }
        if (rub == 0) continue;
        const V3 along = unit(std::abs(v.n.z) < .9f ? cross(Up,v.n) : cross(V3{1,0,0},v.n)), rise = cross(v.n,along);
        constexpr float step = .03f;
        const V3 n = cross(bent(v.p+along*step)-bent(v.p-along*step),bent(v.p+rise*step)-bent(v.p-rise*step));
        v.n = unit(n,v.n);
        v.p = bent(v.p);
        // Gel coat rubs off to the pale laminate and dirt.
        if (v.mat.surface == Surface::Glass || v.mat.surface == Surface::Pane) open = 0;
        v.mat.color = mixColor(mixColor(v.mat.color,0x4a4742,.62f*rub),0x07090a,open);
        v.mat.rough = lerp(v.mat.rough,.88f,std::max(rub,open));
        v.mat.metal *= 1-std::max(.7f*rub,open);
        if (open > .5f) v.mat.glow = 0;
    }
}

void soot(Mesh& wheel) {
    for (auto& v : wheel.vertices) v.mat = {0x100f0e,.96f};
}

} // namespace night

#include "NSMesh.h"
#include <tuple>

namespace night {
namespace {

constexpr float contactHeight = .42f;

// One continuous field for the outer skin, its returns, seals, lamps and hardware.
// Keep coincident panel edges together even when they have different materials.
V3 buckle(V3 p, const Spec& s, std::span<const Damage::Dent> dents, float& wear) {
    V3 shift{};
    const float h = p.z/s.height;
    for (const auto& d : dents) {
        const V2 r = p.xy()-d.center;
        const float square = len2(r);
        if (square >= d.radius*d.radius) continue;
        const float t = 1-square/(d.radius*d.radius);
        const float weight = t*t;
        wear = std::max(wear,weight*d.scrape);

        // A glancing blow presses a belt across the door. At the ends the rails
        // shorten and push up a skewed ridge behind the leading edge of the hood.
        const float across = cross(d.inward,r);
        const float along = dot(d.inward,r);
        const float side = std::abs(d.inward.y);
        const float crease = (along+.17f*across+.12f*std::abs(across))/d.radius;
        const float ridge = smooth(.235f,0,std::abs(crease-.31f));
        const float valley = smooth(.155f,0,std::abs(crease-.075f));
        const float belt = smooth(.26f,0,std::abs(p.z-contactHeight+.062f*across));
        const float depth = weight*std::min(d.depth,.53f*d.radius);
        const float fold = smooth(.012f,.112f,d.depth);
        const float press = 1-.34f*side*(1-belt)-.10f*fold*ridge;
        const float rise = smooth(.17f,.49f,h)*(.058f+.46f*ridge-.14f*valley);
        shift += V3{d.inward*press,fold*(rise*(1-.30f*side)-.038f*(1-belt))}*depth;
    }
    if (len2(shift) == 0) return {};

    const float x = std::abs(p.x), y = std::abs(p.y);
    const float end = smooth(.31f*s.wheelbase,.68f*s.wheelbase,x);
    const float door = smooth(.26f*s.width,.46f*s.width,y)*smooth(.88f,.48f,h);
    shift *= lerp(.78f*door,1.f,end);
    // Reserve the suspension travel and the sweep of the steered shoulders.
    // The shell is cached between strikes, so it must clear later wheel poses.
    const float radius = p.x > 0 ? s.frontRadius : s.rearRadius;
    const float z = p.z-radius;
    const float radial = len(V2{x-.5f*s.wheelbase,z-clamp(z,-.09f,.085f)})-radius-(p.x > 0 ? .028f : 0.f);
    const float lateral = .5f*s.track-y-(p.x > 0 ? .29f : .18f);
    const float gap = len(V2{std::max(0.f,radial),std::max(0.f,lateral)});
    if (gap < .0001f) return {};
    const float arch = .88f*gap*gap/(gap+.12f);

    // Soft limit on accumulated crush. A second strike can deepen an existing
    // crease without folding all the overlapped panels into the same plane.
    const float limit = std::min(arch,lerp(.18f,.45f,end));
    const float ratio = len2(shift)/(limit*limit);
    return shift/std::sqrt(std::sqrt(1+ratio*ratio));
}

void abrade(Mat& m, V3 p, float crush, float wear, const Spec& s) {
    if (m.surface == Surface::Paint) {
        const float rubbed = wear*smooth(.20f,0,std::abs(p.z-contactHeight));
        m.rough = lerp(m.rough,.78f,rubbed);
        m.metal *= 1-.55f*rubbed;
        m.color = mixColor(m.color,0x342f2c,.56f*rubbed);
    } else if (m.surface == Surface::Glass) {
        const float frost = smooth(.029f,.155f,crush);
        m.rough = lerp(m.rough,.42f,frost);
        m.color = mixColor(m.color,0x94adb1,.24f*frost);
    } else if (m.surface == Surface::Plain && m.glow > 0 && std::abs(p.x) > .51f*s.wheelbase) {
        const float broken = smooth(.025f,.062f,crush);
        m.glow *= 1-broken;
        m.rough = lerp(m.rough,.65f,broken);
        m.color = mixColor(m.color,0x20252b,.96f*broken);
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
    const bool pane = surface == Surface::Glass;
    const float severity = pane ? smooth(.105f,.29f,dent.depth)
                                : std::max(dent.scrape,smooth(.025f,.23f,dent.depth));
    if (severity < .04f) return;

    // Anchor a fracture to the nearest exposed pane. A severe end impact can
    // transmit stress to the foot of the windscreen beyond the bumper crush.
    const V3 target{dent.center+dent.inward*(.8f*dent.depth),pane ? .79f*s.height : contactHeight};
    const float reach = pane ? .40f+3.25f*dent.depth : std::min(.52f,dent.radius);
    const V3 outward = unit(V3{-dent.inward,pane ? .8f : .46f});
    float best = reach*reach;
    const Vertex* anchor = nullptr;
    for (const Vertex& v : mesh.vertices) {
        if (v.mat.surface != surface || v.n.z < -.24f) continue;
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
    const float span = pane ? .095f+.29f*severity : std::min(.63f,.66f*dent.radius)*(.38f+.62f*severity);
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
        const V2 along = unit(V2{1,rng.range(-.11f,.11f)});
        const V2 across = right(along);
        const int rows = 1+int(5*severity);
        for (int i=0; i<rows; ++i) {
            const float y = (i-.5f*(rows-1))*.034f+rng.range(-.007f,.007f);
            const V2 offset = across*y+along*(span*rng.range(-.95f,-.19f));
            const V2 end = along*(span*rng.range(.20f,.95f))+across*(y+rng.range(-.009f,.009f));
            const float width = rng.range(.016f,.040f)*(.24f+.76f*severity);
            line(offset,end,width,scuff);
            // Irregular flecks of exposed steel follow the drag direction.
            for (int j=0; j<3; ++j) {
                const float t = j*.30f+rng.range(.01f,.12f);
                const V2 chip = lerp(offset,end,t)+across*(width*rng.range(-.46f,.46f));
                const V2 tip = chip+(end-offset)*rng.range(.035f,.20f);
                line(chip,tip,width*rng.range(.23f,.56f),bare,.0021f);
            }
        }
    }

    const V3 center = anchor->p;
    const auto project = [&](V3 p) { return V2{dot(p-center,u),dot(p-center,v)}; };
    const auto& indices = mesh.indices;
    for (std::size_t i=0; i<indices.size(); i+=3) {
        const Vertex& first = mesh.vertices[indices[i]];
        if (first.mat.surface != surface || dot(first.n,n) < .46f) continue;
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

} // namespace

void deform(Mesh& mesh, const Vehicle& car, bool worldSpace) {
    const Spec& s = spec(car.model);
    if (s.bike || mesh.vertices.empty()) return;
    decltype(car.damage.dents) active{};
    std::size_t count = 0;
    for (const auto& dent : car.damage.dents)
        if (dent.depth > 0 && dent.radius > 0) active[count++] = dent;
    if (!count) return;
    const std::span<const Damage::Dent> dents{active.data(),count};
    const Frame frame = worldSpace ? car.body() : Frame{};
    const auto local = [&](V3 d) { return V3{dot(d,frame.x),dot(d,frame.y),dot(d,frame.z)}; };

    // The enamel is a few broad faces, but each letter has its own corners.
    // Fit one plane across the plate so its ink cannot sink into the backing.
    V3 plate{}, normal{}, center{}, slope{};
    int samples = 0;
    if (!worldSpace && std::any_of(dents.begin(),dents.end(),[](const auto& d) { return d.center.x < 0; })) {
        for (const auto& v : mesh.vertices) {
            if (v.mat.surface != Surface::Letters || v.mat.glow <= 1 || v.p.x >= 0) continue;
            plate += v.p;
            normal = v.n;
            ++samples;
        }
        if (samples) {
            plate = plate/float(samples);
            plate.y = 0;
            float wear = 0;
            const V3 left = buckle(plate-V3{0,.20f,0},s,dents,wear);
            const V3 rightEdge = buckle(plate+V3{0,.20f,0},s,dents,wear);
            center = .5f*(left+rightEdge);
            slope = (rightEdge-left)/.40f;
        }
    }
    const auto bend = [&](V3 p,float& wear) {
        const V3 d = buckle(p,s,dents,wear);
        if (!samples || std::abs(p.y) >= .36f || std::abs(p.x-plate.x) >= .20f) return d;
        const float weight = smooth(.11f,.012f,std::abs(dot(p-plate,normal)))
                           * smooth(.36f,.24f,std::abs(p.y))*smooth(.17f,.094f,std::abs(p.z-plate.z));
        return lerp(d,center+slope*p.y,weight);
    };
    for (auto& vertex : mesh.vertices) {
        const V3 p = local(vertex.p-frame.origin);
        // Live hardware also contains brake calipers and can include the driver.
        // Only the rear aero and the outboard lamp assemblies belong to the shell.
        if (worldSpace && std::abs(p.x) < .5f*s.wheelbase+.30f && !(p.x < -1.4f && p.z > .68f)) continue;
        float wear = 0;
        const V3 delta = bend(p,wear);
        const float crush = len(delta);
        if (crush == 0 && wear == 0) continue;
        abrade(vertex.mat,p,crush,wear,s);
        if (crush == 0) continue;
        vertex.p += frame.vector(delta);

        // Transport each authored normal by the two local surface derivatives.
        // This retains smooth panel shading and the hard splits at folded lips.
        const V3 n = local(vertex.n);
        const V3 u = unit(cross(std::abs(n.z) < .9f ? Up : V3{1,0,0},n));
        const V3 v = cross(n,u);
        const auto tangent = [&](V3 axis) {
            const V3 step = .003f*axis;
            return step+bend(p+step,wear)-delta;
        };
        vertex.n = frame.vector(unit(cross(tangent(u),tangent(v)),n));
    }
    if (worldSpace) return;
    Mesh marks;
    for (std::size_t i=0; i<count; ++i) {
        const Rng rng{mixBits(0x78bd9201u+static_cast<std::uint32_t>(i))};
        scars(mesh,{marks},s,dents[i],Surface::Paint,rng);
        scars(mesh,{marks},s,dents[i],Surface::Glass,rng);
    }
    if (!marks.empty()) mesh.append(marks);
}

} // namespace night

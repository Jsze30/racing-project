#include "NSMesh.h"

namespace night {
namespace {

RGB channel(float value) {
    return static_cast<RGB>(clamp(value, 0.f, 255.f) + .5f);
}

float component(RGB color, int shift) {
    return static_cast<float>((color >> shift) & 255u);
}

// Small trim faces can have an area below the direction threshold in unit().
V3 normalized(V3 v) {
    const float square = len2(v);
    return square > 0 ? v / std::sqrt(square) : Up;
}

Frame axialFrame(V3 origin, V3 axis) {
    const V3 x = normalized(axis);
    const V3 side = cross(Up, x);
    const V3 y = len2(side) > 0 ? normalized(side) : V3{0, 1, 0};
    return {origin, x, y, normalized(cross(x, y))};
}

// Close a UV seam with exactly the same position and normal as its first sample.
V2 circle(int i, int count) {
    return i == count ? V2{1, 0} : dir(Tau * (float(i) / count));
}

void stitch(Geo g, std::uint32_t lower, std::uint32_t upper, int sides,
            bool lowerTip = false, bool upperTip = false) {
    // A pole has one vertex per wedge at its midpoint U, with no closing duplicate.
    for (int i = 0; i < sides; ++i, ++lower, ++upper) {
        if (!lowerTip) g.face(lower, lower + 1, upper);
        if (!upperTip) g.face(upper, lowerTip ? lower : lower + 1, upper + 1);
    }
}

void cap(Geo g, std::uint32_t rim, V3 axis, Mat m, int sides, bool reverse) {
    const auto start = static_cast<std::uint32_t>(g.mesh.vertices.size());
    const V3 normal = normalized(g.frame.vector(reverse ? -axis : axis));
    for (int i = 0; i < sides; ++i) {
        // Reuse the transformed rim positions exactly, splitting only normals and UVs.
        const V3 p = g.mesh.vertices[rim + i].p;
        const V2 uv = (circle(i, sides) + V2{1, 1}) * .5f;
        g.mesh.vertices.push_back({p, normal, uv, m});
        if (i < 2) continue;
        const auto v = start + i;
        if (reverse) g.face(start, v, v - 1);
        else g.face(start, v - 1, v);
    }
}

} // namespace

RGB tint(RGB color, float amount) {
    const auto scale = [&](int shift) { return channel(component(color, shift) * amount); };
    return (scale(16) << 16) | (scale(8) << 8) | scale(0);
}

RGB mixColor(RGB a, RGB b, float t) {
    t = sat(t);
    const auto mix = [&](int shift) { return channel(lerp(component(a, shift), component(b, shift), t)); };
    return (mix(16) << 16) | (mix(8) << 8) | mix(0);
}

void Mesh::append(const Mesh& src) {
    const auto base = static_cast<std::uint32_t>(vertices.size());
    vertices.insert(vertices.end(),src.vertices.begin(),src.vertices.end());
    for (auto index : src.indices) indices.push_back(base + index);
}

void Mesh::append(const Mesh& src, const Frame& frame) {
    const auto base = static_cast<std::uint32_t>(vertices.size());
    const auto vertexCount = src.vertices.size();
    const auto indexCount = src.indices.size();
    Geo g{*this, frame};
    for (std::size_t i = 0; i < vertexCount; ++i) {
        const Vertex& v = src.vertices[i];
        g.vertex(v.p, v.n, v.uv, v.mat);
    }
    for (std::size_t i = 0; i < indexCount; ++i) indices.push_back(base + src.indices[i]);
}

bool Geo::fixture(V2 size, float height, V3 base, Fixture kind, int variant) const {
    if (!mesh.layout) {
        if (!mesh.loose && (kind == Fixture::Solid || mesh.broken.empty())) return false;
        const V3 p = frame.point(base);
        return std::any_of(mesh.broken.begin(), mesh.broken.end(), [&](const auto& entry) { return entry.matches(p); }) != mesh.loose;
    }
    mesh.layout->fixtures.push_back({frame.point(base), size, heading(frame.x.xy()), height, kind,
                                     static_cast<std::uint8_t>(variant)});
    return true;
}

void Geo::roof(V3 center, V3 size) const {
    if (mesh.layout) mesh.layout->roofs.push_back({frame.point(center - Up * (size.z * .5f)), size.xy(), heading(frame.x.xy()), size.z});
}

std::uint32_t Geo::vertex(V3 p, V3 n, V2 uv, Mat m) {
    const auto index = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back({frame.point(p), normalized(frame.vector(n)), uv, m});
    return index;
}

void Geo::face(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
    mesh.indices.push_back(a);
    mesh.indices.push_back(b);
    mesh.indices.push_back(c);
}

void Geo::tri(V3 a, V3 b, V3 c, Mat m) {
    const V3 n = cross(b - a, c - a);
    if (len2(n) == 0) return;
    const auto start = vertex(a, n, {0, 0}, m);
    vertex(b, n, {1, 0}, m);
    vertex(c, n, {0, 1}, m);
    face(start, start + 1, start + 2);
}

void Geo::quad(V3 a, V3 b, V3 c, V3 d, Mat m, V2 repeat, V2 offset) {
    panel(a, b, c, d, m, offset, offset + V2{repeat.x, 0}, offset + repeat, offset + V2{0, repeat.y});
}

void Geo::panel(V3 a, V3 b, V3 c, V3 d, Mat m, V2 uvA, V2 uvB, V2 uvC, V2 uvD) {
    const V3 abc = cross(b - a, c - a);
    const V3 acd = cross(c - a, d - a);
    const V3 n = abc + acd;
    if (len2(n) == 0) return;
    const auto start = vertex(a, n, uvA, m);
    vertex(b, n, uvB, m);
    vertex(c, n, uvC, m);
    vertex(d, n, uvD, m);

    // On twisted road panels use the diagonal with the smaller change in slope.
    const float agreement = dot(abc, acd);
    if (agreement <= 0 || agreement * agreement < .999999f * len2(abc) * len2(acd)) {
        const V3 bcd = cross(c - b, d - b);
        const V3 bda = cross(d - b, a - b);
        if (dot(normalized(bcd), normalized(bda)) > dot(normalized(abc), normalized(acd))) {
            if (len2(bcd) > 0) face(start + 1, start + 2, start + 3);
            if (len2(bda) > 0) face(start + 1, start + 3, start);
            return;
        }
    }
    if (len2(abc) > 0) face(start, start + 1, start + 2);
    if (len2(acd) > 0) face(start, start + 2, start + 3);
}

void Geo::box(V3 center, V3 size, Mat m, float yaw) {
    const V2 forward = dir(yaw);
    const V3 x{forward * (.5f * std::abs(size.x)), 0};
    const V3 y{right(forward) * (.5f * std::abs(size.y)), 0};
    const V3 z = Up * (.5f * std::abs(size.z));
    const V3 a = center - x - y, b = center + x - y, c = center + x + y, d = center - x + y;
    quad(a + z, b + z, c + z, d + z, m);
    quad(d - z, c - z, b - z, a - z, m);
    quad(a - z, b - z, b + z, a + z, m);
    quad(b - z, c - z, c + z, b + z, m);
    quad(c - z, d - z, d + z, c + z, m);
    quad(d - z, a - z, a + z, d + z, m);
}

void Geo::beam(V3 a, V3 b, float width, float height, Mat m) {
    const float length = len(b - a);
    if (length == 0) return;
    local(axialFrame((a + b) * .5f, b - a)).box({}, {length, width, height}, m);
}

void Geo::tube(V3 a, V3 b, float radius, Mat m, int sides, bool caps) {
    cone(a, b, radius, radius, m, sides, caps);
}

void Geo::cone(V3 a, V3 b, float r0, float r1, Mat m, int sides, bool caps) {
    const float length = len(b - a);
    if (length == 0 || r0 < 0 || r1 < 0 || (r0 == 0 && r1 == 0)) return;
    sides = std::max(3, sides);
    const Frame basis = axialFrame(a, b - a);
    const V3 slope = basis.x * ((r0 - r1) / length);
    const auto ring = [&](V3 center, float radius, float v) {
        const auto start = static_cast<std::uint32_t>(mesh.vertices.size());
        const bool tip = radius == 0;
        const int count = tip ? sides : sides + 1;
        for (int i = 0; i < count; ++i) {
            const float u = (i + (tip ? .5f : 0.f)) / sides;
            const V2 p = tip ? dir(Tau * u) : circle(i, sides);
            const V3 radial = basis.y * p.x + basis.z * p.y;
            vertex(center + radial * radius, radial + slope, {u, v}, m);
        }
        return start;
    };
    const auto lower = ring(a, r0, 1);
    const auto upper = ring(b, r1, 0);
    stitch(*this, lower, upper, sides, r0 == 0, r1 == 0);
    if (caps && r0 > 0) cap(*this, lower, basis.x, m, sides, true);
    if (caps && r1 > 0) cap(*this, upper, basis.x, m, sides, false);
}

void Geo::ellipsoid(V3 center, V3 radii, Mat m, int sides, int rings) {
    if (radii.x <= 0 || radii.y <= 0 || radii.z <= 0) return;
    sides = std::max(3, sides);
    rings = std::max(2, rings);
    std::uint32_t previous = 0;
    for (int j = 0; j <= rings; ++j) {
        const auto start = static_cast<std::uint32_t>(mesh.vertices.size());
        const float t = float(j) / rings;
        const bool pole = j == 0 || j == rings;
        const V2 latitude = pole ? V2{0, 2 * t - 1} : dir(Pi * (t - .5f));
        const int count = pole ? sides : sides + 1;
        for (int i = 0; i < count; ++i) {
            const float u = (i + (pole ? .5f : 0.f)) / sides;
            const V3 p{pole ? V2{} : circle(i, sides) * latitude.x, latitude.y};
            const V3 offset{p.x * radii.x, p.y * radii.y, p.z * radii.z};
            const V3 n{p.x / radii.x, p.y / radii.y, p.z / radii.z};
            vertex(center + offset, n, {u, 1 - t}, m);
        }
        if (j > 0) stitch(*this, previous, start, sides, j == 1, pole);
        previous = start;
    }
}

void Geo::torus(V3 center, V3 axis, float major, float minor, Mat m, int sides, int rings) {
    if (len2(axis) == 0 || major <= 0 || minor <= 0) return;
    sides = std::max(3, sides);
    rings = std::max(3, rings);
    const Frame basis = axialFrame(center, axis);
    std::uint32_t previous = 0;
    for (int j = 0; j <= rings; ++j) {
        const auto start = static_cast<std::uint32_t>(mesh.vertices.size());
        const V2 section = circle(j, rings);
        for (int i = 0; i <= sides; ++i) {
            const V2 p = circle(i, sides);
            const V3 radial = basis.y * p.x + basis.z * p.y;
            const V3 n = radial * section.x + basis.x * section.y;
            vertex(center + radial * major + n * minor, n, {float(i) / sides, 1 - float(j) / rings}, m);
        }
        if (j > 0) stitch(*this, previous, start, sides);
        previous = start;
    }
}

void Geo::text(V3 center, V3 read, V3 up, std::string_view value, float height, Mat m, float aspect) {
    if (value.empty() || height <= 0 || aspect <= 0 || len2(read) == 0) return;
    read = normalized(read);
    const V3 normal = cross(up, read);
    if (len2(normal) == 0) return;
    // Local X reads to the right and local Y runs down the atlas.
    Geo sign = local(Frame{center, read, normalized(cross(normal, read)), normalized(normal)});
    const float width = height * aspect;
    const float half = .5f * height;
    const float mid = .5f * float(value.size());
    m.surface = Surface::Letters;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const auto code = static_cast<unsigned char>(value[i]);
        if (code == ' ' || code >= 128) continue;
        const V2 uv{(code % 16) / 16.f, (code / 16) / 8.f};
        const float left = (float(i) - mid) * width;
        const float right = (float(i + 1) - mid) * width;
        sign.quad({left, -half, 0}, {right, -half, 0}, {right, half, 0}, {left, half, 0},
                  m, {1.f / 16, 1.f / 8}, uv);
    }
}

void Geo::poster(V3 center, V3 read, int campaign, float width, float height, float power) {
    if (campaign < 0 || campaign >= CampaignCount || width <= 0 || height <= 0) return;
    const V3 side = unit(read) * (.5f * width);
    const V3 rise = Up * (.5f * height);
    const V2 topLeft = campaignUV(campaign, {0, 0});
    const V2 bottomRight = campaignUV(campaign, {1, 1});
    quad(center - side + rise, center + side + rise, center + side - rise, center - side - rise,
         {0xffffff, .34f, 0, power, Surface::Display}, bottomRight - topLeft, topLeft);
}

// Bend each branch down at the tips. The lighting normal follows the
// crown across the fold instead of treating it as a pair of flat sheets.
void Geo::bough(V3 center, V3 across, V3 rise, int image, RGB tone) {
    const V2 uv{(image%4)*.25f+.002f, (image/4)*.25f+.002f};
    const float sag = len(across)*.18f;
    // Mostly lit from above, or sheets that cross look like folded cards.
    const V3 normal = normalized(cross(rise, across))*.45f+Up*.45f;
    const V3 tangent = normalized(across);
    const auto start = static_cast<std::uint32_t>(mesh.vertices.size());
    for (int i=-1; i<=1; ++i) {
        const V3 edge = center+across*float(i)-Up*(i*i*sag);
        V3 n = normal+tangent*(float(i)*.55f);
        const float u = float(i+1)*.123f;
        vertex(edge+rise, n+Up*.32f, uv+V2{u,0}, {tone,.58f,0,.29f,Surface::Foliage});
        vertex(edge-rise, n, uv+V2{u,.246f}, {tint(tone,.8f),.71f,0,.12f,Surface::Foliage});
    }
    for (int i=0; i<2; ++i) {
        const auto a=start+i*2;
        face(a, a+2, a+3);
        face(a, a+3, a+1);
    }
}

// Sprays stand on the crown like shingles, their stalks inside and their tips up and out, with sky between them.
// Leaves face away from the middle of the crown and get darker towards it.
void Geo::leafCluster(V3 center, V3 radius, float wind, RGB tintColor, Rng rng, int detail, bool flowering) {
    auto scale = [radius](V3 axis) { return V3{axis.x*radius.x,axis.y*radius.y,axis.z*radius.z}; };
    const float phase = rng.range(0,Tau);
    const RGB leaf = mixColor(tintColor,0xffffff,.84f);
    const V3 heart = frame.point(center);
    const float reach = std::max({radius.x,radius.y,radius.z});
    // Leaves keep their real size. A larger crown gets more sprays, not larger ones.
    const float full = detail ? .78f : .60f, size = std::min(full,(detail ? 1.9f : 1.05f)/reach);
    const int count = std::min(36,int((detail ? 6 : 12)*(full*full)/(size*size)+.5f));
    const auto shape = [&](std::size_t first, float light) {
        for (Vertex& v:std::span{mesh.vertices}.subspan(first)) {
            const V3 away = v.p-heart;
            v.n = normalized(away+Up*(.3f*reach));
            v.mat.color = tint(v.mat.color,lerp(.60f,1.18f,sat(len(away)/reach))*light);
        }
    };
    const int picture = flowering ? Picture::Bloom : Picture::Spray;
    // Two large sprays through the middle close the crown. From afar it has few others, up close they are its dark inside.
    if (detail || reach>.7f) for (int i=0; i<2; ++i) {
        const auto first = mesh.vertices.size();
        const float half = detail ? 1.f : .72f;
        bough(center,scale(V3{dir(phase+Pi*.5f*float(i)),0})*(.98f*half),scale(Up)*half,picture+i,leaf);
        shape(first,detail ? 1.f : .62f);
    }
    for (int i=0; i<count; ++i) {
        const float height = lerp(-.60f,.94f,(float(i)+rng.value())/float(count));
        const V3 out{dir(phase+2.4f*float(i))*std::sqrt(1-height*height),height};
        // The lowest sprays rise more, or they would stick out flat like boards.
        const V3 grow = normalized(out*.62f+Up*(rng.range(.24f,.60f)+.8f*sat(.2f-height))+V3{right(out.xy())*rng.range(-.60f,.60f),0});
        const V3 across = normalized(cross(grow,out))*(rng.index(2) ? -1.f : 1.f);
        const float spread = size*rng.range(.84f,1.16f);
        const auto first = mesh.vertices.size();
        bough(center+scale(out)*((1.03f-.95f*size)*rng.range(.78f,1.24f))+V3{.08f*wind*(1+height),0,0},scale(across)*spread,scale(grow)*spread,
              picture+rng.index(flowering ? 2 : 4),tint(leaf,rng.range(.86f,1.16f)));
        shape(first,.83f+.19f*height);
    }
}

void Geo::interior(V3 center, V3 read, int room, float width, float height, float power, bool plaza) {
    if (room < 0 || room >= 16 || width <= 0 || height <= 0) return;
    const V3 side = unit(read) * (.5f * width);
    const V3 rise = Up * (.5f * height);
    // Key the view to the window, so neighboring rooms can differ without
    // changing the tenant or shifting the furniture as detail levels switch.
    const V3 p = frame.point(center);
    const auto key = [](float v) { return std::uint32_t(std::lround(v * 4.f)); };
    const auto view = mixBits(key(p.x) * 73856093u ^ key(p.y) * 19349663u ^ key(p.z) * 83492791u);
    const bool mirror = (view & 2u) != 0;
    const int row = room / 4 + (view & 1u ? 4 : 0);
    const V2 topLeft{(room % 4) * .25f + (mirror ? .244f : .006f), row * .125f + .003f};
    // Carry the room's mean radiance on the pane and pavement. The
    // material traces its interior in pane space instead of displaying a photo.
    constexpr RGB floorLight[2][16]{
        {0x52321b,0x153336,0x4a2b1d,0x515155,0x4c2e1b,0x1a2b42,0x5e3035,0x673f1f,
         0x562d20,0x47524a,0x486177,0x402a2d,0x1f3163,0x6e4226,0x543d34,0x56707d},
        {0x5c3f30,0x2a1d52,0x393d2c,0x5c4d45,0x834e25,0x253352,0x6f2e19,0x515039,
         0x78442f,0x936e46,0x556a8c,0x683c3f,0x39717e,0x7d4d2d,0x5b3f30,0x396e69}
    };
    const RGB tintColor=floorLight[view&1u][room];
    quad(center - side + rise, center + side + rise, center + side - rise, center - side - rise,
         {tintColor,.28f,.085f,power,Surface::Interior}, {mirror ? -.238f : .238f,.119f}, topLeft);
    if (!plaza || frame.origin.z!=6.f) return;
    // Only the exposed side bays have this much clear paving. Fade out
    // under the sill and across the stone before reaching the raised walk.
    const V3 outward=unit(cross(Up,read));
    center.z=Shelf+.007f-frame.origin.z;
    constexpr float reach=3.72f;
    constexpr V2 profile[]{{.10f,0},{.78f,1},{1.52f,.72f},{2.54f,.23f},{reach,0}};
    const V3 edge=frame.point(center+outward*reach);
    const V3 across=frame.vector(side);
    if (terrainAt((edge-across).xy())!=6.f || terrainAt((edge+across).xy())!=6.f) return;
    constexpr float lateral[]{-1.f,-.56f,.56f,1.f};
    for (const auto [distance,amount] : profile) {
        for (float t : lateral) {
            const float glow=std::abs(t)==1.f ? 0 : power*.23f*amount;
            const V3 point=center+outward*distance-side*(t*(.94f+.092f*distance));
            const auto i=vertex(point,Up,{distance,t},night::glow(tintColor,glow));
            if (distance==profile[0].x || t==lateral[0]) continue;
            constexpr auto stride=std::size(lateral);
            face(i-stride-1,i-1,i);
            face(i-stride-1,i,i-stride);
        }
    }
}

} // namespace night

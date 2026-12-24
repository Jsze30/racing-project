#include "Host/NSUpload.h"
#include "Drive/NSMesh.h"
#include "ProceduralMeshComponent.h"

namespace night::host {
namespace {

constexpr float SkyRadius = 12000.f;

// Work in linear radiance. Put the peak in the floating-point glow channel so
// the dark end of the sky still gets the full precision of vertex color.
Mat skyMaterial(V3 light) {
    const float peak = std::max({light.x, light.y, light.z});
    const V3 color = light / peak;
    const FColor rgb = FLinearColor(color.x, color.y, color.z).ToFColor(true);
    const RGB packed = (RGB(rgb.R) << 16) | (RGB(rgb.G) << 8) | RGB(rgb.B);
    return {packed, 1, 0, peak, Surface::Sky};
}

float skyNoise(V2 p) {
    const float x = std::floor(p.x), y = std::floor(p.y);
    const float u = smooth(0, 1, p.x - x), v = smooth(0, 1, p.y - y);
    const auto sample = [](int i, int j) {
        const auto hash = mixBits(std::uint32_t(i) * 0x9e3779b9u + std::uint32_t(j) * 0x85ebca6bu);
        return float(hash >> 8) * (2.f / 16777216.f) - 1.f;
    };
    const int i = int(x), j = int(y);
    return lerp(lerp(sample(i, j), sample(i + 1, j), u),
                lerp(sample(i, j + 1), sample(i + 1, j + 1), u), v);
}

float cloudField(V2 p) {
    // Bend the large cells before layering smaller scallops along their edges.
    p += V2{skyNoise(p * .71f), skyNoise(p * .71f + V2{17, 31})} * .64f;
    float field = 0, weight = .56f;
    for (int octave = 0; octave < 5; ++octave) {
        field += weight * skyNoise(p);
        p = p * 1.63f + right(p) * 1.21f + V2{7.2f, 3.1f};
        weight *= .52f;
    }
    return field;
}

V3 skyLight(V3 ray, V3 moon, float* transmission = nullptr) {
    const float height = std::max(0.f, ray.z);
    const float south = smooth(.29f, .98f, ray.y);
    const float haze = std::exp(-height * 5.8f);
    const float distance = len(ray - moon);
    const float aureole = std::exp(-distance * 6.f);
    const float halo = .25f * aureole + 1.4f * std::exp(-distance * 47.f);

    // Opening over the south channel, with a shorter amber return from Kiln.
    const float kilns = smooth(.68f, 1.f, ray.x);
    const float port = (.15f + .85f * south + .44f * kilns) * haze;
    V3 light = V3{.038f, .049f, .211f} + V3{.126f, .076f, .173f} * haze
             + V3{.302f, .065f, .013f} * port * haze;

    float cover = 0;
    if (ray.z > 0) {
        // Project through a curved cloud deck to compress the distant banks
        // without a singularity at the horizon or a longitude seam.
        const V2 deck = ray.xy() / (.24f + height);
        const V2 p{deck.x * 1.52f + deck.y * .48f, deck.y * 2.31f - deck.x * .69f};
        const float opening = south * .39f + .65f * (1.f - smooth(.04f, .29f, distance));
        const float bank = cloudField(p + V2{8.3f, -5.1f}) - opening;
        const float wisps = skyNoise({p.x * 2.7f, 11.f * p.y + 1.8f * bank});
        const float depth = bank + .079f * wisps;
        cover = smooth(.006f, .105f, height) * smooth(-.24f, .29f, depth);

        // Silver light catches thinner edges. Dense lower clouds pick up the
        // colored bounce of the harbor and shade the stars behind them.
        const float rim = 1.f - smooth(-.06f, .33f, depth);
        const V3 clouds = V3{.024f, .021f, .079f}
                        + V3{.15f, .064f, .159f} * haze
                        + V3{.39f, .113f, .071f} * port
                        + V3{.14f, .13f, .28f} * (rim * (.42f + 3.7f * aureole));
        light = lerp(light, clouds, cover);
    }
    if (transmission) *transmission = (1.f - cover) * smooth(.07f, .36f, height);
    light += V3{.61f, .76f, 1.f} * (halo * (1.f - .84f * cover));
    return lerp(V3{.009f, .011f, .027f}, light, smooth(-.23f, -.009f, ray.z));
}

void skyDome(Geo g, V3 moon) {
    // One vertex at each pole. Merge adjacent rings by azimuth, so thinning
    // them toward the zenith leaves no T-junctions. All faces look inward.
    auto previous = g.vertex(-Up * SkyRadius, Up, {}, skyMaterial(skyLight(-Up, moon)));
    int previousCount = 1;
    auto ring = [&](float altitude) {
        const float radius = std::cos(radians(altitude));
        const float height = std::sin(radians(altitude));
        const int count = std::max(1, int(840 * radius + .5f));
        const auto start = std::uint32_t(g.mesh.vertices.size());
        for (int i = 0; i < count; ++i) {
            const V3 ray = count == 1 ? Up : V3{dir(Tau * i / count) * radius, height};
            g.vertex(ray * SkyRadius, -ray, {}, skyMaterial(skyLight(ray, moon)));
        }
        int i = 0, j = 0;
        while (i < previousCount || j < count) {
            const auto a = previous + i % previousCount;
            const auto b = start + j % count;
            if ((i + 1) * count <= (j + 1) * previousCount) {
                ++i;
                if (previousCount > 1) g.face(a, b, previous + i % previousCount);
            } else {
                ++j;
                if (count > 1) g.face(a, b, start + j % count);
            }
        }
        previous = start;
        previousCount = count;
    };

    for (float altitude : {-72.f, -45.f, -24.f, -12.f, -6.f, -3.f, -1.5f, -.6f}) ring(altitude);
    for (int i = 0; i < 84; ++i) ring(30.f * i / 84);
    for (int i = 0; i <= 80; ++i) ring(30.f + 60.f * i / 80);
}

void skyStars(Geo g, V3 moon) {
    Rng rng{0x5341424cu};
    constexpr float radius = SkyRadius - 60;
    for (int i = 0; i < 780; ++i) {
        const float z = rng.range(.08f, 1.f);
        const V2 bearing = dir(rng.value() * Tau);
        const V3 ray{bearing * std::sqrt(1 - z * z), z};
        if (len2(ray - moon) < .005f) continue;
        float transmission;
        const V3 background = skyLight(ray, moon, &transmission);
        if (transmission < .18f) continue;

        const float magnitude = rng.value();
        const float bright = magnitude * magnitude * magnitude;
        const V3 tint = lerp(V3{.55f, .72f, 1.f}, V3{1.f, .84f, .65f}, rng.value());
        const V3 core = background + tint * ((1.9f + 13.f * bright) * transmission);
        const float width = radius * (.0012f + .0011f * bright);
        const V3 center = ray * radius, side{right(bearing), 0}, up = cross(ray, side);
        const auto hub = g.vertex(center, -ray, {}, skyMaterial(core));
        const Mat edge = skyMaterial(background);
        for (int k = 0; k < 6; ++k) {
            const V2 offset = dir(Tau * k / 6) * width;
            g.vertex(center + side * offset.x + up * offset.y, -ray, {}, edge);
            g.face(hub, hub + 1 + (k + 1) % 6, hub + 1 + k);
        }
    }
}

void skyCrescent(Geo g, const Frame& moon) {
    // Project the lit part of a sphere between the elliptical terminator
    // and the circular limb. Both curves meet at a single point at each tip.
    constexpr int rows = 56, columns = 8;
    constexpr float distance = SkyRadius - 120;
    constexpr float radius = distance * .023f;
    const V3 center = moon.x * distance;
    const Mat tip = skyMaterial({3.5f, 3.8f, 4.1f});
    const auto bottom = g.vertex(center - moon.z * radius, -moon.x, {}, tip);
    for (int i = 1; i < rows; ++i) {
        const V2 arc = dir(Pi * i / rows);
        for (int j = 0; j < columns; ++j) {
            const float t = float(j) / (columns - 1);
            const float x = arc.y * lerp(.51f, 1.f, t);
            const V3 p = center + (moon.y * x - moon.z * arc.x) * radius;
            const float relief = .92f + .08f * skyNoise(V2{x, arc.x} * 9.f);
            const float power = 3.5f + 31.f * std::sqrt(t * arc.y) * relief;
            const V3 pearl = lerp(V3{.69f, .78f, 1.f}, V3{1.f, .95f, .83f}, t);
            const auto v = g.vertex(p, -moon.x, {}, skyMaterial(pearl * power));
            if (j == 0) continue;
            if (i == 1) g.face(bottom, v - 1, v);
            else {
                g.face(v - columns - 1, v - 1, v - columns);
                g.face(v - columns, v - 1, v);
            }
        }
    }
    const auto top = g.vertex(center + moon.z * radius, -moon.x, {}, tip);
    for (int j = 1; j < columns; ++j) g.face(top - j - 1, top, top - j);
}

} // namespace

UProceduralMeshComponent* createSky(AActor* owner) {
    const Frame moon = pose({}, radians(24), radians(14), radians(31));
    Mesh data;
    data.vertices.reserve(112000);
    data.indices.reserve(654000);
    Geo g{data};
    skyDome(g, moon.x);
    skyStars(g, moon.x);
    skyCrescent(g, moon);

    auto upload = createUpload(owner);
    auto* sky = upload->create(false);
    sky->bNeverDistanceCull = true;
    upload->set(sky, data);
    return sky;
}

} // namespace night::host

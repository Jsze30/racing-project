#include "Host/NSUpload.h"
#include "Host/NSPresentation.h"
#include "Drive/NSMesh.h"
#include "Components/SceneCaptureComponentCube.h"
#include "Engine/TextureCube.h"
#include "Engine/TextureRenderTargetCube.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Math/Float16Color.h"
#include "ProceduralMeshComponent.h"
#include "TextureResource.h"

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

float cloudField(V2 p, int octaves) {
    float field = 0, weight = .56f;
    for (int octave = 0; octave < octaves; ++octave) {
        field += weight * skyNoise(p);
        p = p * 1.63f + right(p) * 1.21f + V2{7.2f, 3.1f};
        weight *= .575f;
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
    // The city lights the dust above it: pink over its streets, amber over the port, and little of either overhead.
    V3 light = V3{.037f, .042f, .098f} + V3{.190f, .092f, .150f} * haze
             + V3{.330f, .110f, .034f} * port * haze
             + V3{.210f, .078f, .074f} * std::exp(-height * 17.f);

    float cover = 0;
    if (ray.z > 0) {
        // Compress distant banks into the haze. Both projections use the
        // same offshore wind and meet continuously around the horizon.
        const V2 wind{ray.x + .21f * ray.y, ray.y - .21f * ray.x};
        const float opening = south * .48f + .65f * (1.f - smooth(.04f, .29f, distance));
        const V2 distant = wind / (.19f + height);
        const float veil = skyNoise({distant.x * 2.7f, distant.y * 1.4f})
                         + .5f * skyNoise({distant.x * 5.5f, distant.y * 4.1f});
        const float mist = smooth(.01f, .09f, height) * (1.f - smooth(.15f, .5f, height))
                         * smooth(.06f, .65f, veil - opening * 2.f);
        light += (V3{.030f, .025f, .044f} + V3{.078f, .034f, .02f} * port) * mist;

        const V2 deck = V2{wind.x * 3.15f, wind.y * 1.85f} / (.33f + height);
        V2 p = deck + V2{9.1f, -6.1f};
        p += V2{skyNoise(p * .71f), skyNoise(p * .71f + V2{17, 31})} * .52f;
        const float density = cloudField(p, 5);
        const float depth = density - opening;
        const float bank = smooth(.015f, .12f, height) * smooth(-.13f, .19f, depth);
        cover = bank + (1.f - bank) * mist * .46f;

        if (bank > 0) {
            // Sample slightly lower in the sky. Exposed undersides pick up city
            // light, while thin upper edges catch the cooler moonlight.
            const float relief = density - cloudField(p + deck * .044f, 3);
            const float bounce = smooth(.015f, .46f, relief);
            const float rim = (1.f - smooth(-.03f, .24f, depth))
                            * (.48f + 1.07f * smooth(-.08f, .23f, -relief));
            const V3 clouds = V3{.028f, .027f, .050f}
                            + V3{.180f, .085f, .140f} * haze
                            + V3{.32f, .102f, .065f} * port
                            + V3{.118f, .134f, .210f} * (rim * (.86f + 5.f * aureole))
                            + V3{.182f, .114f, .172f} * (bounce * (.1f + 1.1f * haze + port));
            light = lerp(light, clouds, bank);
        }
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
    // Concentrate samples on cloud edges just above the skyline.
    for (int i = 0; i < 8; ++i) ring(.5f * i);
    for (int i = 0; i < 64; ++i) ring(4.f + .25f * i);
    for (int i = 0; i < 20; ++i) ring(20.f + .5f * i);
    for (int i = 0; i <= 62; ++i) ring(30.f + 60.f * i / 62);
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
        const V3 core = background + tint * ((.30f + 2.6f * bright) * transmission);
        const float width = radius * (.00081f + .00045f * bright);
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

UTextureCube* createAmbientCube() {
    constexpr int size = 64;
    auto* cube = UTextureCube::CreateTransient(size, size, PF_FloatRGBA);
    if (!cube) return nullptr;
    cube->SRGB = false;
    auto& data = cube->GetPlatformData()->Mips[0].BulkData;
    auto* pixels = static_cast<FFloat16Color*>(data.Lock(LOCK_READ_WRITE));
    for (int y = 0; y < size; ++y) {
        const float v = (y + .5f) * (2.f / size) - 1.f;
        for (int x = 0; x < size; ++x) {
            const float u = (x + .5f) * (2.f / size) - 1.f;
            // The six faces share one angular skyline. Reflection highlights
            // vary with direction while the diffuse light stays balanced.
            const V3 basis[] = {{1,-v,-u},{-1,-v,u},{u,1,v},{u,-1,-v},{u,-v,1},{-u,-v,-1}};
            const float invLength = 1.f / std::sqrt(1.f + u * u + v * v);
            for (int face = 0; face < 6; ++face) {
                const V3 normal = basis[face] * invLength;
                const float height = normal.z;
                const float angle = std::atan2(normal.y,normal.x);
                const float horizon = smooth(-.30f,-.02f,height) * (1.f-smooth(.12f,.52f,height));
                const float profile = .24f*std::cos(3*angle+.6f) + .17f*std::sin(5*angle)
                                    + .13f*std::cos(8*angle-.9f) + .09f*std::sin(13*angle);
                const float sky = lerp(1.30f, .72f, smooth(0.f, 1.f, height));
                const float light = lerp(.14f,sky,smooth(-.30f,0.f,height)) * (1.f+horizon*profile);
                pixels[(face * size + y) * size + x] = FFloat16Color(FLinearColor(light, light, light));
            }
        }
    }
    data.Unlock();
    cube->UpdateResource();
    return cube;
}

USceneCaptureComponentCube* createMirror(AActor* owner, const TCHAR* name) {
    auto* target = LoadObject<UTextureRenderTargetCube>(nullptr,*FString::Printf(TEXT("/Game/Generated/%s.%s"),name,name));
    if (!target) {
        UE_LOG(LogTemp,Error,TEXT("Missing Nightspan mirror %s"),name);
        return nullptr;
    }
    target->UpdateResourceImmediate(true);
    auto* camera = NewObject<USceneCaptureComponentCube>(owner,NAME_None,RF_Transient);
    camera->SetMobility(EComponentMobility::Movable);
    camera->SetAbsolute(true,true,true);
    camera->bCaptureEveryFrame = false;
    camera->bCaptureOnMovement = false;
    camera->CaptureSource = SCS_SceneColorHDR; // Alpha stays 1 where nothing stands.
    camera->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    // Registration rebuilds ShowFlags from these overrides.
    camera->SetShowFlagSettings({
        {TEXT("DynamicShadows"),false}, {TEXT("Translucency"),false}, {TEXT("Fog"),false}, {TEXT("AntiAliasing"),false}
    });
    camera->TextureTarget = target;
    camera->RegisterComponent();
    return camera;
}

void setAround(UObject* world, FName parameter, FLinearColor value) {
    static TWeakObjectPtr<UMaterialParameterCollection> around;
    if (!around.IsValid()) around = LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/Game/Generated/MPC_NS_Around.MPC_NS_Around"));
    if (around.IsValid()) UKismetMaterialLibrary::SetVectorParameterValue(world,around.Get(),parameter,value);
}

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

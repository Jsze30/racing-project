#include "Host/NSPresentation.h"
#include "Drive/NSSkyport.h"
#include "Drive/NSSpeedway.h"

#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PlanarReflectionComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SceneCaptureComponentCube.h"
#include "Components/SkyLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Scene.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "Engine/VolumeTexture.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "RenderingThread.h"
#include "TextureResource.h"

#include "Async/Async.h"

namespace night::host {

void applyQuality(Quality quality, FIntPoint viewport) {
    const bool high = quality == Quality::High;
    auto set = [](const TCHAR* name, int32 value) {
        if (auto* variable = IConsoleManager::Get().FindConsoleVariable(name))
            variable->Set(value, ECVF_SetByCode);
    };
    set(TEXT("r.TemporalAA.Upsampling"), 1);
    // Shade signs and vehicle lamps in one pass instead of one pass each.
    set(TEXT("r.UseClusteredDeferredShading_ToBeRemoved"), 1);
    // Leave the instruments at native Retina resolution. Bound the 3D
    // image and temporal history separately on large or external displays.
    const double pixels = double(viewport.X) * viewport.Y;
    const double history = high ? 3840. * 2160 : 1280. * 720;
    const double render = high ? 2048. * 1152 : 960. * 540;
    const int32 output = FMath::Clamp(FMath::RoundToInt(100 * std::sqrt(history / pixels)), 1, 100);
    const int32 primary = FMath::Clamp(FMath::RoundToInt(10000 * std::sqrt(render / pixels) / output), 50, 100);
    set(TEXT("r.SecondaryScreenPercentage.GameViewport"), output);
    set(TEXT("r.ScreenPercentage"), primary);
    // On High the 3D image gives up some sharpness before the game gives up its frame rate.
    set(TEXT("r.DynamicRes.OperationMode"), high ? 2 : 0);
    set(TEXT("r.DynamicRes.MinScreenPercentage"), 50);
    set(TEXT("r.DynamicRes.MaxScreenPercentage"), primary);
    set(TEXT("r.DynamicRes.FrameTimeBudget"), 15);
    UE_LOG(LogTemp, Display, TEXT("Nightspan viewport=%dx%d render=%d%% output=%d%%"),
           viewport.X,viewport.Y,primary,output);
    set(TEXT("r.MaxAnisotropy"), high ? 16 : 4);
    set(TEXT("r.Streaming.PoolSize"), high ? 960 : 384);
    set(TEXT("r.Streaming.MipBias"), high ? 0 : 1);
    set(TEXT("r.ShadowQuality"), high ? 4 : 3);
    set(TEXT("r.LightFunctionQuality"), 1);
    set(TEXT("r.Shadow.MaxResolution"), high ? 1024 : 512);
    set(TEXT("r.SSR.Quality"), high ? 2 : 1);
    set(TEXT("r.AmbientOcclusionLevels"), high ? 2 : 1);
    set(TEXT("r.BloomQuality"), high ? 4 : 3);
    // The velocity pass below keeps the player and wheels sharp at the edges.
    set(TEXT("r.MotionBlurQuality"), 0);
    set(TEXT("r.VolumetricFog.GridPixelSize"), 12);
    set(TEXT("r.VolumetricFog.GridSizeZ"), 72);
    capFrames(quality, true);
}

void capFrames(Quality quality, bool foreground) {
    if (auto* cap = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
        cap->Set(!foreground ? 10 : quality == Quality::High ? 60 : 30, ECVF_SetByCode);
}

namespace {

FVector centimeters(V3 p) {
    return FVector(p.x, p.y, p.z) * 100.0;
}

template<class T>
T* worldComponent(AActor* owner) {
    auto* component = NewObject<T>(owner, NAME_None, RF_Transient);
    component->SetMobility(EComponentMobility::Movable);
    component->SetAbsolute(true, true, true);
    return component;
}

// Linear weights. Keep sky, cockpit and bright edge signs in the histogram
// without letting any one of them drive adaptation on a tight turn.
UTexture2D* roadMeter() {
    constexpr int width = 64, height = 32;
    uint8 weights[width * height];
    for (int y = 0; y < height; ++y) {
        const float v = (y + .5f) / height;
        const float row = smooth(.20f, .45f, v) * smooth(.93f, .70f, v);
        for (int x = 0; x < width; ++x) {
            const float u = (x + .5f) / width;
            weights[y * width + x] = uint8(13 + 242 * row * smooth(.5f, .25f, std::abs(u - .5f)));
        }
    }
    auto* texture = UTexture2D::CreateTransient(width, height, PF_G8, NAME_None,
                                               TConstArrayView64<uint8>(weights, width * height));
    texture->SRGB = false;
    texture->UpdateResource();
    return texture;
}

UPostProcessComponent* film(AActor* owner, UCameraComponent* camera) {
    camera->SetPostProcessBlendWeight(0);
    auto* volume = worldComponent<UPostProcessComponent>(owner);
    volume->bUnbound = true;
    volume->Priority = 10;
    auto& p = volume->Settings;
    p.bOverride_WhiteTemp = true;
    p.WhiteTemp = 4300;
    p.bOverride_AutoExposureMethod = true;
    p.AutoExposureMethod = AEM_Histogram;
    p.bOverride_AutoExposureMeterMask = true;
    p.AutoExposureMeterMask = roadMeter();
    p.bOverride_AutoExposureBias = true;
    p.AutoExposureBias = 0;
    p.bOverride_AutoExposureMinBrightness = true;
    p.AutoExposureMinBrightness = 1.7f;
    p.bOverride_AutoExposureMaxBrightness = true;
    p.AutoExposureMaxBrightness = 2.8f;
    p.bOverride_AutoExposureSpeedUp = true;
    p.AutoExposureSpeedUp = 1.5f;
    p.bOverride_AutoExposureSpeedDown = true;
    p.AutoExposureSpeedDown = 1;
    p.bOverride_LocalExposureHighlightContrastScale = true;
    p.LocalExposureHighlightContrastScale = 1;
    p.bOverride_LocalExposureHighlightThreshold = true;
    p.LocalExposureHighlightThreshold = 1.3f;
    p.bOverride_LocalExposureShadowContrastScale = true;
    p.LocalExposureShadowContrastScale = 1;
    p.bOverride_LocalExposureShadowThreshold = true;
    p.LocalExposureShadowThreshold = 1;

    p.bOverride_FilmSlope = true;
    p.FilmSlope = .90f;
    p.bOverride_FilmToe = true;
    p.FilmToe = .465f;
    p.bOverride_FilmShoulder = true;
    p.FilmShoulder = .26f;
    p.bOverride_FilmBlackClip = true;
    p.FilmBlackClip = 0;
    p.bOverride_FilmWhiteClip = true;
    p.FilmWhiteClip = .04f;
    p.bOverride_BloomMethod = true;
    p.BloomMethod = BM_SOG;
    p.bOverride_BloomIntensity = true;
    p.BloomIntensity = .49f;
    p.bOverride_BloomThreshold = true;
    p.BloomThreshold = .82f;
    p.bOverride_Sharpen = true;
    p.bOverride_LensFlareIntensity = true;
    p.LensFlareIntensity = 0;
    p.bOverride_VignetteIntensity = true;
    p.VignetteIntensity = .22f;

    p.bOverride_DynamicGlobalIlluminationMethod = true;
    p.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    p.bOverride_ReflectionMethod = true;
    p.ReflectionMethod = EReflectionMethod::ScreenSpace;
    p.bOverride_ScreenSpaceReflectionIntensity = true;
    p.ScreenSpaceReflectionIntensity = 95;
    p.bOverride_ScreenSpaceReflectionQuality = true;
    p.bOverride_ScreenSpaceReflectionMaxRoughness = true;
    p.bOverride_AmbientOcclusionIntensity = true;
    p.AmbientOcclusionIntensity = .94f;
    p.bOverride_AmbientOcclusionRadiusInWS = true;
    p.AmbientOcclusionRadiusInWS = true;
    p.bOverride_AmbientOcclusionRadius = true;
    p.AmbientOcclusionRadius = 85;
    p.bOverride_AmbientOcclusionQuality = true;
    // Things that nearly touch also shade the light that the street throws back. See HiddenShare.
    p.bOverride_AmbientOcclusionStaticFraction = true;
    p.AmbientOcclusionStaticFraction = HiddenShare;
    p.bOverride_MotionBlurAmount = true;
    p.bOverride_MotionBlurMax = true;
    p.bOverride_MotionBlurTargetFPS = true;
    p.MotionBlurAmount = 0;
    p.MotionBlurMax = 3.5f;
    p.MotionBlurTargetFPS = 60;
    volume->RegisterComponent();
    return volume;
}

// Keeps what the city throws back on the textures that every lit material reads.
class CityLight {
    // Outlives this while a pass still runs.
    std::shared_ptr<Surroundings> grid = std::make_shared<Surroundings>();
    TFuture<std::vector<Surroundings::Brick>> pass;
    std::array<UVolumeTexture*, 3> textures{};
    bool near = false;
    float sunny = 1, usual = 0;

    void upload(std::vector<Surroundings::Brick> bricks) {
        std::array<FTextureResource*, 3> to{};
        for (std::size_t i = 0; i < to.size(); ++i) to[i] = textures[i]->GetResource();
        ENQUEUE_RENDER_COMMAND(NightspanCityLight)([to, bricks = std::move(bricks)](FRHICommandListImmediate& commands) {
            constexpr int side = Surroundings::Side;
            for (const auto& brick : bricks) {
                std::array<std::array<FFloat16Color, side * side * side>, 3> texels;
                for (std::size_t i = 0; i < brick.points.size(); ++i) {
                    const auto& p = brick.points[i];
                    texels[0][i] = FLinearColor(p.bounce.x,p.bounce.y,p.bounce.z,p.share);
                    texels[1][i] = FLinearColor(p.lean.x,p.lean.y,p.lean.z,p.sun);
                    texels[2][i] = FLinearColor(p.shut.x,p.shut.y,p.shut.z,p.spread);
                }
                const FUpdateTextureRegion3D region(brick.x * side,brick.y * side,brick.z * side,0,0,0,side,side,side);
                for (std::size_t i = 0; i < to.size(); ++i)
                    if (to[i] && to[i]->TextureRHI)
                        commands.UpdateTexture3D(to[i]->TextureRHI,0,region,side * sizeof(FFloat16Color),
                            side * side * sizeof(FFloat16Color),reinterpret_cast<const uint8*>(texels[i].data()));
            }
        });
    }

public:
    CityLight() {
        const TCHAR* names[]{TEXT("Bounce"),TEXT("Lean"),TEXT("Shut")};
        for (std::size_t i = 0; i < textures.size(); ++i) {
            textures[i] = LoadObject<UVolumeTexture>(nullptr,*FString::Printf(TEXT("/Game/Generated/T_NS_%s.T_NS_%s"),names[i],names[i]));
            if (!textures[i]) UE_LOG(LogTemp,Error,TEXT("Missing Nightspan light texture %s"),names[i]);
#if WITH_EDITOR
            // Until a texture is built, the editor shows a smaller one in its place.
            if (textures[i]) textures[i]->BlockOnAnyAsyncBuild();
#endif
        }
    }

    void update(V3 eye, const Frame& ahead, const SkyLight& light, std::span<const std::shared_ptr<const LitTile>> tiles) {
        if (!textures[0] || !textures[1] || !textures[2]) {
            near = true;
            return;
        }
        if (pass.IsValid()) {
            if (!pass.IsReady()) return;
            upload(pass.Consume());
            near = grid->settled(100);
        }
        // Nothing else works on the grid now.
        sunny = grid->sunlit(ahead,light.sun);
        usual = grid->mean();
        for (const auto& tile : tiles) grid->show(tile);
        pass = Async(EAsyncExecution::ThreadPool,[grid = grid,eye,light] {return grid->work(eye,light,grid->settled(1e5f) ? .004 : .04);});
    }

    bool settled() const { return near; }
    float sunlit() const { return sunny; } // Share of the road in view.
    float mean() const { return usual; }
};

UDirectionalLightComponent* atmosphere(AActor* owner, USkyLightComponent*& ambient, UExponentialHeightFogComponent*& fog) {
    // Filter a neutral hemisphere once. The live sun and moon are separate
    // light sources, so their old positions never get baked into the paint.
    ambient = worldComponent<USkyLightComponent>(owner);
    ambient->SourceType = SLS_SpecifiedCubemap;
    ambient->bRealTimeCapture = false;
    ambient->CubemapResolution = 64;
    ambient->Cubemap = createAmbientCube();
    ambient->bLowerHemisphereIsBlack = false;
    ambient->SetCastShadows(false);
    ambient->RegisterComponent();

    // Rays travel away from the crescent at azimuth 24 and elevation 14.
    auto* key = worldComponent<UDirectionalLightComponent>(owner);
    key->SetWorldRotation(FRotator(-14, -156, 0));
    key->SetCastShadows(false);
    key->SetAtmosphereSunLight(false);
    key->SetUseTemperature(true);
    key->SetTemperature(9100);
    key->SetIntensity(3.15f);
    key->SetLightSourceAngle(3.2f);
    key->SetSpecularScale(.22f);
    // The shadow map starts a hand's breadth away from whatever throws the shadow.
    key->ContactShadowLength = 35;
    key->ContactShadowLengthInWS = true;
    key->RegisterComponent();

    fog = worldComponent<UExponentialHeightFogComponent>(owner);
    fog->SetWorldLocation(FVector::ZeroVector);
    fog->SetVolumetricFog(false);
    fog->SetVolumetricFogAlbedo(FColor(195,209,230));
    fog->SetVolumetricFogScatteringDistribution(.28f);
    fog->SetVolumetricFogExtinctionScale(1.1f);
    fog->SetVolumetricFogDistance(9800);
    // Keep the chase camera and bodywork clear, then ease into the light pools.
    fog->SetVolumetricFogStartDistance(650);
    fog->SetVolumetricFogNearFadeInDistance(1200);
    fog->SetStartDistance(4000);
    fog->SetFogCutoffDistance(2450000);
    fog->SetFogDensity(.013f);
    fog->SetFogHeightFalloff(.12f);
    fog->SetSecondFogHeightFalloff(.015f);
    fog->SetFogInscatteringColor(FLinearColor(.15f, .116f, .29f));
    fog->SetDirectionalInscatteringColor(FLinearColor(.042f, .051f, .09f));
    fog->SetDirectionalInscatteringExponent(12);
    fog->RegisterComponent();
    return key;
}

template<class T = USpotLightComponent>
T* makeLocal(AActor* owner, bool headlamp = false, bool mast = false) {
    auto* light = worldComponent<T>(owner);
    light->SetCastShadows(headlamp);
    light->SetUseInverseSquaredFalloff(true);
    light->SetIntensityUnits(ELightUnits::Lumens);
    light->SetSourceRadius(headlamp ? 4.f : 10.f);
    light->SetVolumetricScatteringIntensity(headlamp ? .24f : 1.4f);
    if (headlamp) {
        // Near things would burn out in a beam strong enough to reach far down the road.
        light->SetUseInverseSquaredFalloff(false);
        light->SetLightFalloffExponent(1);
        light->SetUseTemperature(true);
        light->SetTemperature(4300);
        light->SetSpecularScale(.3f);
    }
    // The shared pass skips ambient occlusion. A contact shadow length keeps the
    // street lamps out of it, so cars stay grounded under them.
    if (mast) light->ContactShadowLength = .001f;
    light->SetIntensity(0);
    light->RegisterComponent();
    return light;
}

void aim(UPointLightComponent* light, const Lamp& lamp, bool headlamp = false, float roll = 0, const Frame* frame = nullptr) {
    if (auto* spot = Cast<USpotLightComponent>(light)) {
        const V3 d = lamp.direction;
        FRotator facing = FVector(d.x, d.y, d.z).Rotation();
        facing.Roll = FMath::RadiansToDegrees(roll);
        if (frame) facing=FRotationMatrix::MakeFromXZ(centimeters(frame->x),centimeters(frame->z)).Rotator();
        spot->SetWorldLocationAndRotation(centimeters(lamp.p), facing);
        // What moves only has spots. A flame lights everything below it.
        const float cone = lamp.cone > 0 ? lamp.cone : 80.f;
        spot->SetOuterConeAngle(cone);
        spot->SetInnerConeAngle(cone * .54f);
    } else {
        light->SetWorldLocation(centimeters(lamp.p));
    }
    light->SetAttenuationRadius(100 * lamp.radius);
    if (!headlamp) {
        const RGB c = lamp.color;
        light->SetLightFColor(FColor(uint8(c >> 16), uint8(c >> 8), uint8(c)));
    }
}

void aimHeadlamp(USpotLightComponent* light, Lamp lamp, const Vehicle& v, const City& city) {
    if (v.onLoop()) {
        const Frame body=v.body();
        aim(light,lamp,true,0,&body);
        return;
    }
    if (v.freeMotion() || v.overboard) {
        aim(light,lamp,true,v.roll);
        return;
    }
    // Level against the occupied deck. A little fork dive and lean still reach the cutoff.
    V2 slope;
    city.driveHeight(v.p,city.sample(v.p,v.road),&slope);
    const V2 forward = unit(lamp.direction.xy(),dir(v.yaw));
    const float grade = std::atan(dot(slope,forward));
    const float bank = -std::atan(cross(forward,slope)*std::cos(grade));
    const float pitch = v.pitch + .88f*clamp(grade-v.pitch,-radians(4),radians(4));
    const float roll = lerp(bank,v.roll,.04f);

    // Swing the virtual source with the same correction so leaning doesn't lower it
    // or throw it across the lane. Retain the lateral offset of a surviving lamp.
    const Frame body = v.body();
    const V3 arm = lamp.p - body.origin;
    const Frame mount = pose(body.origin,v.yaw,pitch,roll);
    lamp.p = mount.point({dot(arm,body.x),dot(arm,body.y),dot(arm,body.z)});
    lamp.direction = {forward*std::cos(pitch),std::sin(pitch)};
    aim(light,lamp,true,roll);
}

// Reserve hardware lights by use so a dense shopping street can't evict
// the road pools. Positions survive cell replacement and vector reordering.
template<int CoreLimit, int Capacity>
class Fixtures {
    struct Slot {
        USpotLightComponent* spot = nullptr;
        UPointLightComponent* point = nullptr;
        UPointLightComponent* light = nullptr;
        V3 position{};
        float power = 0, fade = 0;
        bool wanted = false;
    };
    struct Candidate {
        const Lamp* lamp = nullptr;
        Slot* incumbent = nullptr;
        float score = 0;
    };
    std::array<Slot, Capacity> slots{};
    std::array<Candidate, Capacity> best{};
    int limit = Capacity, count = 0;

public:
    void init(AActor* owner, bool mast) {
        for (auto& slot : slots) slot.spot = makeLocal(owner, false, mast);
    }

    void begin(bool high) {
        limit = high ? Capacity : CoreLimit;
        count = 0;
        for (auto& slot : slots) slot.wanted = false;
    }

    void consider(const Lamp& lamp, float score) {
        if (score <= 0) return;
        Candidate entry{&lamp, nullptr, score};
        for (auto& slot : slots) {
            if (slot.fade > 0 && len2(lamp.p - slot.position) < .001f) {
                entry.incumbent = &slot;
                entry.score *= 1.2f;
                break;
            }
        }
        if (count == limit && entry.score <= best[count - 1].score) return;
        int i = std::min(count, limit - 1);
        while (i > 0 && best[i - 1].score < entry.score) {
            best[i] = best[i - 1];
            --i;
        }
        best[i] = entry;
        count = std::min(limit, count + 1);
    }

    void commit(float dt, float strength) {
        if (dt <= 0) return;
        for (int i = 0; i < count; ++i)
            if (best[i].incumbent) best[i].incumbent->wanted = true;
        const float step = dt / .2f;
        int occupied = 0;
        for (auto& slot : slots) {
            if (slot.fade == 0) continue;
            slot.fade = approach(slot.fade, slot.wanted ? 1.f : 0.f, step);
            slot.light->SetIntensity(strength * slot.power * smooth(0, 1, slot.fade));
            if (slot.fade > 0) ++occupied;
        }
        for (int i = 0; i < count && occupied < limit; ++i) {
            if (best[i].incumbent) continue;
            const Lamp& lamp = *best[i].lamp;
            for (auto& slot : slots) {
                if (slot.fade > 0) continue;
                slot.position = lamp.p;
                slot.power = lamp.power;
                slot.fade = sat(step);
                if (lamp.cone == 0 && !slot.point)
                    slot.point = makeLocal<UPointLightComponent>(slot.spot->GetOwner());
                slot.light = lamp.cone == 0 ? slot.point : slot.spot;
                aim(slot.light, lamp);
                slot.light->SetSpecularScale(lamp.specular);
                slot.light->SetIntensity(strength * slot.power * smooth(0, 1, slot.fade));
                ++occupied;
                break;
            }
        }
    }
};

// The old flood-table streets share one datum. Capture lanterns and signs
// above the crown, so the asphalt cannot occlude its own reflection.
UPlanarReflectionComponent* streetMirror(AActor* owner) {
    auto* mirror = worldComponent<UPlanarReflectionComponent>(owner);
    mirror->SetWorldLocation(FVector(0,0,604));
    mirror->SetWorldScale3D(FVector(175,175,1));
    mirror->bShowPreviewPlane = false;
    mirror->ScreenPercentage = 25;
    mirror->MaxViewDistanceOverride = 14000;
    mirror->DistanceFromPlaneFadeoutStart = 23;
    mirror->DistanceFromPlaneFadeoutEnd = 46;
    mirror->AngleFromPlaneFadeStart = 15;
    mirror->AngleFromPlaneFadeEnd = 30;
    mirror->NormalDistortionStrength = 310;
    mirror->PrefilterRoughness = .014f;
    mirror->PrefilterRoughnessDistance = 2200;
    mirror->ExtraFOV = 2;
    mirror->SetShowFlagSettings({
        {TEXT("DynamicShadows"),false}, {TEXT("VolumetricFog"),false},
        {TEXT("Translucency"),false}, {TEXT("Fog"),false}, {TEXT("SpotLights"),false}, {TEXT("PointLights"),false}
    });
    mirror->SetVisibility(false);
    mirror->RegisterComponent();
    return mirror;
}

// From 0 in the door of a garage to 1 well inside.
float indoors(V3 p) {
    float in = smooth(0,20,skyport::hangarDepth(p));
    for (const Garage& room : Garages)
        if (std::abs(p.z - room.pad.p.z) < room.ceiling) in = std::max(in, smooth(1,6,room.depth(p.xy())));
    return in;
}

class NightLighting final : public Lighting {
    UProceduralMeshComponent* sky;
    UPostProcessComponent* volume;
    UMaterialInstanceDynamic* dome = nullptr;
    UMaterialInstanceDynamic* frost = nullptr;
    int32 frostSlot = INDEX_NONE;
    UMaterialInstanceDynamic* roadMotion = nullptr;
    int32 motionSlot = INDEX_NONE;
    Frame lastSight{};
    USkyLightComponent* ambient = nullptr;
    UExponentialHeightFogComponent* fog = nullptr;
    UDirectionalLightComponent* key;
    UPlanarReflectionComponent* mirror = nullptr;
    std::array<URectLightComponent*, 2> strips{};
    USpotLightComponent* bayKey = nullptr;
    URectLightComponent* bayFill = nullptr;
    Quality quality;
    USpotLightComponent* head = nullptr;
    // Allow for two tail lamps and a reverse lamp without evicting the
    // nearest cars' beams when the player changes gear or steps on the brake.
    std::array<USpotLightComponent*, 3 + 3*3> moving{};
    Fixtures<6, 12> roads;
    Fixtures<4, 10> signs;
    int pictures = 0;
    USceneCaptureComponentCube* skyMirror = nullptr;
    FVector filmedSun = FVector::ZeroVector;
    V2 filmedAir{};

    // Sun and clouds move slowly. Film them again for lacquer and glass once they look different.
    void filmSky(const FVector& sun, V2 air) {
        if (!skyMirror) return;
        const FVector toward = sun.GetSafeNormal();
        if (pictures > 3 && FVector::DotProduct(toward,filmedSun) > .99997 && len2(air - filmedAir) < .02f*.02f) return;
        skyMirror->SetWorldLocation(sky->GetComponentLocation());
        skyMirror->CaptureSceneDeferred();
        filmedSun = toward;
        filmedAir = air;
    }
    float sunlit = 1; // Road in view that lies in the sun, as the eye has got used to it.
    CityLight city;

    FLinearColor shutter(const Game& game, const Lens& lens, float dt) {
        const Frame before = lastSight;
        lastSight = pose(lens.p,lens.yaw,lens.pitch,lens.roll);
        if (game.paused() || game.tripod || game.gridView() || pictures < 2 || dt <= 0 || dt >= .125f)
            return FLinearColor::Transparent;
        const auto* pawn = Cast<APawn>(volume->GetOwner());
        const auto* driver = pawn ? pawn->GetController<APlayerController>() : nullptr;
        if (driver && driver->PlayerCameraManager && driver->PlayerCameraManager->bGameCameraCutThisFrame)
            return FLinearColor::Transparent;

        // locateCraft also puts the current boat or aircraft velocity on the player.
        const Vehicle& car = game.player;
        const float speed = len(car.velocity.xy());
        const float rush = smooth(4.f,15.f,speed);
        const bool chase = game.lastView == View::Chase || game.filtered.lookBack;
        if (rush <= 0) return FLinearColor::Transparent;
        float boost = car.burn, strength = 1.f;
        if (game.showPlane()) {
            const auto& pilot = game.pilot;
            if (pilot.impact > 0 || pilot.plane.damage >= 1) return FLinearColor::Transparent;
            // Expose the passing ground only on a low run. A jet can travel
            // several times as far as a car during the same exposure.
            const float above = lens.p.z - flightSurface(*game.city,lens.p.xy());
            strength = smooth(110.f,12.f,above) * std::min(1.f,50.f/speed);
            boost = pilot.boost;
        } else if (game.showBoat()) {
            const Boat& boat = game.skipper.boat;
            if (boat.capsized || boat.aground) return FLinearColor::Transparent;
            strength = smooth(.35f,.05f,boat.air) * smooth(8.f,2.f,std::max(boat.slam,boat.impact));
            boost = boat.boost;
        } else {
            if (car.tumbling || car.overboard || car.wreck.out() || car.rider.off() || game.jumping())
                return FLinearColor::Transparent;
            if (car.crashSpeed > 5.f) strength = smooth(.08f,.35f,car.crashAge);
        }

        // Velocity is displacement per picture. Express the shutter in
        // sixtieths of a second and the full trail as a fraction of image height.
        const float fast = smooth(12.f,42.f,speed);
        const float cabin = !chase && game.lastView == View::Cockpit ? .78f : 1.f;
        // Only road chase had extra exposure on boost. Keep that spring and
        // let the other chase views respond solely to the speed gained.
        const float chaseBoost = game.mode() == Mode::Road ? .12f*game.rig.rush : 0.f;
        const float duration = (.90f + .80f*fast + (chase ? chaseBoost : .46f*boost)) * cabin;
        const float limit = (.022f + .016f*fast + (chase ? .007f*smooth(38.f,85.f,speed) : .006f*boost)) * cabin;

        // Forward travel leaves the vanishing point sharp. Rotation moves it
        // too, so limit the angle exposed and close entirely on fast pans.
        const float turn = len(rotationBetween(before,lastSight))/dt;
        const float exposure = std::min(duration,.30f/std::max(.1f,turn)) * smooth(1.3f,.55f,turn);
        return {exposure*rush*strength/(60.f*dt),limit,0,0};
    }

    void preset(Quality next) {
        quality = next;
        const bool high = next == Quality::High;
        if (high && !mirror) mirror = streetMirror(key->GetOwner());
        if (!high && mirror) {
            mirror->DestroyComponent();
            mirror = nullptr;
        }
        fog->SetVolumetricFog(high);
        auto& p = volume->Settings;
        // Core reconstructs from fewer samples. Avoid ringing on neon and wires.
        p.Sharpen = high ? .32f : .40f;
        p.ScreenSpaceReflectionQuality = high ? 75 : 35;
        p.ScreenSpaceReflectionMaxRoughness = high ? .68f : .48f;
        p.AmbientOcclusionQuality = high ? 75 : 40;
    }

    float daylight(const Game& game, V3 eye, const Vehicle& car, float room) {
        const float cycle = float(game.localSeconds / 86400.);
        const float height = game.solarHeight();
        const V3 toward = game.sunward();
        const FVector sun(toward.x, toward.y, toward.z);
        const bool high = quality == Quality::High;
        const float cloud = game.weather.cloud, rain = game.weather.rain;
        const float storm = smooth(.42f,.96f,cloud);
        const float fullDay = smooth(0.f,.80f,height);
        const float rotation = cycle * 360.f - 10.f; // Crescent at 24 degrees at the last sailing.
        sky->SetWorldLocationAndRotation(centimeters(eye), FRotator(0,rotation,0));
        // Around the eye the sky looks the same at any size. It grows with the height, or the sea would end at it far below the
        // horizon. The haze has to reach just as far, and stop before the sky.
        const float wide = std::max(1.f,eye.z/10);
        sky->SetWorldScale3D(FVector(wide));
        fog->SetFogCutoffDistance(2450000*wide);
        if (dome) {
            dome->SetVectorParameterValue(TEXT("Sun"),FLinearColor(sun.X,sun.Y,sun.Z));
            dome->SetVectorParameterValue(TEXT("Air"),FLinearColor(cloud,rain,cycle));
        }
        filmSky(sun,{cloud,rain});

        // Only the occupied deck shades the eye. Keep the sun visible through the openings.
        const float cover = game.city->garageCover(car.p);
        const float shade = 1.f - .7f*smooth(0,7,cover);
        const float depth = cover > 0 ? 0.f : game.city->tunnelDepth(car.p,car.road);
        const float bore = smooth(0,30,depth);
        const float day = game.daylight() * (1.f-bore);
        setAround(sky,TEXT("Air"),{(1.f-bore) * (1.f-smooth(0,7,cover)) * (1.f-room),game.weather.wet,day,city.mean()});
        const float bright = day * shade * lerp(.38f,1.f,fullDay);
        // The surroundings darken a tunnel by themselves. The world outside only fades once its mouth is out of their reach.
        const float outside = game.daylight() * (1.f-smooth(150,210,depth));
        const float direct = smooth(-.02f,.085f,height) * (1.f-bore) * (high ? 1.f : shade);
        const float warm = 1.f-smooth(.02f,.40f,height);
        // Only under a clear, high sun the air clears, the shade gets darker and the film harder. Any other light would leave narrow streets too dark.
        const float crisp = fullDay * (1.f-storm);
        const bool sunlight = height > -.02f;
        // Swap direction at zero direct light, between moonset and sunrise.
        const float moonlight = 3.15f * (1.f-smooth(-.22f,-.02f,height));
        const float daylightLux = lerp(54.f,108.f,smooth(.02f,.66f,height)) * direct;
        key->SetWorldRotation(sunlight ? (-sun).Rotation() : FRotator(-14, -156+rotation, 0));
        key->SetCastShadows(high || (sunlight && height > 0));
        // The moon is too faint for shadows further out to show.
        key->SetDynamicShadowDistanceMovableLight(!high ? 4600.f : sunlight ? 25000.f : 10000.f);
        key->SetDynamicShadowCascades(!high ? 1 : sunlight ? 3 : 2);
        key->SetIntensity(moonlight * (1.f-bore) * (1.f-.41f*storm)
                          + daylightLux * (1.f-.915f*storm));
        key->SetTemperature(sunlight ? lerp(4700.f,2800.f,warm*(1.f-storm)) : 9100.f);
        key->SetLightSourceAngle(sunlight ? 1.0f + 4.f*storm : 3.2f);
        key->SetSpecularScale(sunlight ? lerp(.50f,.36f,storm) : .26f);

        const FLinearColor openSky(.53f,.765f,1.f), stormSky(.72f,.80f,.94f);
        const FLinearColor skyColor = lerp(openSky,stormSky,storm);
        // At night a lit city glows back from its sky, so that no wall falls to black.
        ambient->SetLightColor(lerp(FLinearColor(.72f,.62f,1.f),skyColor,outside));
        ambient->SetIntensity(1.f + outside * lerp(.38f,1.f,fullDay) * (17.f - 1.7f*crisp - 2.f*storm));

        const FLinearColor nightFog = high ? FLinearColor(.067f,.064f,.164f) : FLinearColor(.15f,.116f,.29f);
        const FLinearColor noonFog(3.65f,5.45f,8.2f), lowFog(2.1f,.82f,.72f);
        const FLinearColor haze = lerp(noonFog,lowFog,warm*(1.f-storm));
        // Harbor mist sits low in clear air, thickens at twilight and rises in rain.
        const float twilight = 1.f - smooth(.02f,.22f,std::abs(height));
        const float clearDensity = lerp(high ? .0145f : .0115f, lerp(.0088f,.0035f,crisp),day);
        // At noon the next few crossings are clear, and only what lies behind them fades.
        fog->SetStartDistance(lerp(high ? 0.f : 4000.f,22000.f,day*crisp));
        fog->SetFogDensity(clearDensity + .0016f*twilight*(1.f-bore) + .024f*rain);
        fog->SetFogHeightFalloff(lerp(.17f,.12f,rain));
        // A thin haze reaches above the roofs and sets the towers of the skyline apart.
        fog->SetSecondFogDensity(lerp(.003f,.0055f,day)*(1.f-bore));
        fog->SetFogInscatteringColor(lerp(nightFog, haze*(shade*(1.f-.58f*storm)), day));
        // From high up one sees far more of it, and against the pale sky its warmth would end in a hard line.
        const FLinearColor sunHaze = lerp(FLinearColor(1.65f,.88f,.47f),FLinearColor(.50f,.52f,.58f),smooth(50.f,170.f,eye.z)*crisp);
        fog->SetDirectionalInscatteringColor(lerp(FLinearColor(.042f,.051f,.09f),sunHaze,direct*(1.f-storm)));

        auto& p = volume->Settings;
        // The eye settles on the lamps of a room.
        const float shift = std::log2(1.f + 7.f * bright * (1.f-.52f*storm)) * (1.f-.45f*room);
        p.WhiteTemp = lerp(4300.f,6500.f,std::max(day,.6f*room));
        // In stops. The eye opens in the shade of a street and closes on a sunlit one, however much of the other it sees.
        const float open = sunlight ? sunlit * (1.f-storm) : 0.f;
        p.AutoExposureMinBrightness = 1.7f + (.7f*open - .05f)*shift;
        p.AutoExposureMaxBrightness = 2.8f + (.45f*open + .2f)*shift;
        // Light walls fill a room, but the meter looks at its dark floor.
        p.AutoExposureBias = -.5f*room;
        // By day, large areas far too bright are developed darker on their own, so that the sky keeps its color above a street in the shade.
        p.LocalExposureHighlightContrastScale = lerp(1.f,.5f,sat(shift/3));
        // The same for large areas far too dark, which opens the ground under a deck and leaves small shadows alone.
        p.LocalExposureShadowContrastScale = lerp(1.f,.5f,sat(shift/3));
        p.FilmToe = lerp(.465f,.40f + .05f*crisp,sat(shift/3));
        p.FilmSlope = lerp(.90f,.90f + .03f*crisp,sat(shift/3));
        p.FilmShoulder = lerp(.26f,.32f,sat(shift/3));
        p.BloomIntensity = lerp(.49f,.29f,day);
        return day * shade;
    }

public:
    NightLighting(AActor* owner, UCameraComponent* camera, Quality initial)
        : sky(createSky(owner)), volume(film(owner, camera)),
          key(atmosphere(owner,ambient,fog)), quality(initial) {
        preset(initial);
        dome = sky->CreateDynamicMaterialInstance(int32(Surface::Sky));
        if (!dome) UE_LOG(LogTemp,Error,TEXT("Missing Nightspan sky material"));
        skyMirror = createMirror(owner,TEXT("T_NS_SkyMirror"));
        if (skyMirror) skyMirror->ShowOnlyComponent(sky);
        auto* panel = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Generated/M_NS_Frost.M_NS_Frost"));
        if (panel) {
            frost = UMaterialInstanceDynamic::Create(panel,volume);
            frostSlot = volume->Settings.WeightedBlendables.Array.Emplace(0.f,frost);
        } else UE_LOG(LogTemp,Error,TEXT("Missing Nightspan frost material"));
        if (auto* material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Generated/M_NS_RoadMotion.M_NS_RoadMotion"))) {
            roadMotion=UMaterialInstanceDynamic::Create(material,volume);
            motionSlot=volume->Settings.WeightedBlendables.Array.Emplace(0.f,roadMotion);
        } else UE_LOG(LogTemp,Error,TEXT("Missing Nightspan road motion material"));
        const FVector eye = camera->GetComponentLocation();
        sky->SetWorldLocation(eye);
        // The garage uses two soft inspection strips that reflect along the fenders.
        for (int i = 0; i < 2; ++i) {
            auto* strip = worldComponent<URectLightComponent>(owner);
            strip->SetCastShadows(false);
            strip->SetIntensityUnits(ELightUnits::Lumens);
            strip->SetSourceWidth(520.f);
            strip->SetSourceHeight(55.f);
            strip->SetAttenuationRadius(860.f);
            strip->SetSpecularScale(.56f);
            strip->SetLightFColor(i ? FColor(136,206,255) : FColor(255,208,186));
            strip->SetIntensity(0);
            strip->RegisterComponent();
            strips[i] = strip;
        }
        // The display floor and the takeoff roll share these fixed roof fittings.
        const V3 target{0,2,1.5f};
        bayKey = makeLocal(owner);
        aim(bayKey,{skyport::ShowFloor+skyport::HangarKey,0xffdfb9,52,0,unit(target-skyport::HangarKey),39});
        bayKey->SetSourceRadius(65.f);
        bayKey->SetSpecularScale(.55f);
        bayKey->SetVolumetricScatteringIntensity(.22f);
        bayKey->ContactShadowLength = 24.f;
        bayKey->ContactShadowLengthInWS = true;
        bayKey->SetCastShadows(true);

        bayFill = worldComponent<URectLightComponent>(owner);
        bayFill->SetWorldLocationAndRotation(centimeters(skyport::ShowFloor+skyport::HangarFill),
            FRotationMatrix::MakeFromXY(centimeters(target-skyport::HangarFill),FVector::ForwardVector).Rotator());
        bayFill->SetCastShadows(false);
        bayFill->SetIntensityUnits(ELightUnits::Lumens);
        bayFill->SetSourceWidth(600.f);
        bayFill->SetSourceHeight(115.f);
        bayFill->SetAttenuationRadius(5200.f);
        bayFill->SetLightFColor(FColor(173,215,255));
        bayFill->SetVolumetricScatteringIntensity(.18f);
        bayFill->SetIntensity(0);
        bayFill->RegisterComponent();

        auto* beam = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Generated/M_NS_LowBeam.M_NS_LowBeam"));
        if (!beam) UE_LOG(LogTemp, Error, TEXT("Missing Nightspan low beam material"));
        head = makeLocal(owner, true);
        head->SetLightFunctionMaterial(beam);
        for (auto& light : moving) light = makeLocal(owner);
        roads.init(owner, true);
        signs.init(owner, false);
    }

    bool settled() const override { return city.settled(); }

    void backdrop(const Canvas& canvas) override {
        if (!frost) return;
        static const FName names[]{TEXT("Frost0"),TEXT("Frost1"),TEXT("Frost2"),TEXT("Frost3")};
        // The faintest resting pane, the race map, still gets its full blur.
        constexpr float resting = .29f;
        FLinearColor radii = FLinearColor::Transparent, strength = FLinearColor::Transparent;
        int32 count = 0;
        for (const auto& item : canvas.items) {
            if (item.kind != Glyph::Glass) continue;
            const FLinearColor bounds(item.a.x / canvas.width,item.a.y / canvas.height,
                                      item.b.x / canvas.width,item.b.y / canvas.height);
            frost->SetVectorParameterValue(names[count],bounds);
            radii.Component(count) = item.size / std::min(canvas.width,canvas.height);
            strength.Component(count) = sat(item.alpha / resting);
            if (++count == int32(UE_ARRAY_COUNT(names))) break;
        }
        volume->Settings.WeightedBlendables.Array[frostSlot].Weight = count || pictures <= 2 ? 1.f : 0.f;
        if (!count) return;
        for (; count < int32(UE_ARRAY_COUNT(names)); ++count)
            frost->SetVectorParameterValue(names[count],FLinearColor::Transparent);
        frost->SetVectorParameterValue(TEXT("FrostRadii"),radii);
        frost->SetVectorParameterValue(TEXT("FrostStrength"),strength);
    }

    void update(const Game& game, std::span<const Lamp> vehicles,
                std::span<const Lamp> street, std::vector<std::shared_ptr<const LitTile>> tiles, float dt) override {
        if (game.quality != quality) preset(game.quality);
        const Lens lens = game.camera();
        if (roadMotion) {
            const FLinearColor settings = shutter(game,lens,dt);
            const bool expose = settings.R > 0 || pictures < 2;
            volume->Settings.WeightedBlendables.Array[motionSlot].Weight = expose ? 1.f : 0.f;
            if (expose) roadMotion->SetVectorParameterValue(TEXT("Shutter"),settings);
        }
        const Vehicle car = game.visible();
        const float room = indoors(car.p);
        // The loading screen hides the first two pictures. Light what is seldom seen there,
        // so that its shaders are not first built in the middle of a drive.
        const bool rehearsal = ++pictures <= 2;
        if (mirror) {
            const bool visible = rehearsal || (game.weather.wet > .04f && lens.p.z > 6.08f && car.p.z < 10.f);
            if (mirror->IsVisible() != visible) mirror->SetVisibility(visible);
        }
        // The limits of the exposure hold at once, so they may only move as fast as an eye.
        sunlit = FMath::FInterpConstantTo(sunlit,smooth(.3f,.9f,city.sunlit()),dt,.7f);
        const float day = daylight(game,lens.p,car,room);
        const auto color = [](FLinearColor c) {return V3{c.R,c.G,c.B};};
        const FVector sun = -key->GetForwardVector();
        city.update(lens.p,pose(lens.p,lens.yaw,car.pitch),{{float(sun.X),float(sun.Y),float(sun.Z)},
            color(FLinearColor::MakeFromColorTemperature(key->Temperature)) * key->Intensity,
            color(ambient->GetLightColor()) * ambient->Intensity,1.f - game.daylight()},tiles);
        // The road fleet supplies the player's low beam first. Planes and boats use ordinary landing lights.
        const bool away=game.shown()!=Mode::Road;
        if (!away && !vehicles.empty()) aimHeadlamp(head,vehicles[0],car,*game.city);
        // In a lit garage a beam made for dark streets would burn out the wall in front of the car.
        head->SetIntensity(away || vehicles.empty() ? 0.f : vehicles[0].power * lerp(1.12f,.08f,day * (1.f - .65f * game.weather.rain))
                                                  * (1.f - .75f * room));
        // Keep the bay lit while the chase camera crosses the threshold behind the tail.
        const float nearBay = smooth(130,75,len(car.p-skyport::ShowFloor));
        bayKey->SetIntensity(74000.f * nearBay);
        // Light without any wide lamp is a shader of its own. A start in the bay has to build that one behind the loading screen too.
        bayFill->SetIntensity(pictures == 3 ? 0.f : 30000.f * nearBay);
        // The start and finish shots borrow the garage lights at half strength.
        const bool inspecting = rehearsal || game.screen == Screen::Garage || game.setup();
        const float inspect = away ? 0.f : inspecting ? 1.f : .5f * sat(game.rig.reveal);
        for (int i = 0; i < 2; ++i) {
            if (inspect > 0) {
                const Frame bay = car.body();
                const V3 pos = bay.point({.2f, i ? 3.35f : -3.35f, i ? 2.9f : 3.9f});
                const V3 aim = bay.point({.2f,0,.72f}) - pos;
                strips[i]->SetWorldLocationAndRotation(centimeters(pos),centimeters(aim).Rotation());
            }
            strips[i]->SetIntensity(inspect * (i ? 860.f : 1360.f));
        }

        const bool high = quality == Quality::High;
        roads.begin(high);
        signs.begin(high);
        const std::size_t movingLimit = high ? moving.size() : 3 + 2;
        std::size_t used = 0;
        // Then come brake lights and traffic in range order. These lamps follow their mounts every tick.
        for (std::size_t i = away ? 0 : 1; i < vehicles.size() && used < movingLimit; ++i) {
            const Lamp& lamp = vehicles[i];
            if (lamp.power <= 0) continue;
            auto* spot = moving[used++];
            aim(spot, lamp);
            spot->SetSpecularScale(lamp.specular);
            spot->SetIntensity(lamp.power * (1.f - day));
        }
        while (used < moving.size()) moving[used++]->SetIntensity(0);

        const V3 view = pose({}, lens.yaw, lens.pitch).x;
        const V3 driver = car.p;
        const V3 ahead = driver + car.velocity * .18f;
        for (const Lamp& lamp : street) {
            if (lamp.power <= 0) continue;

            // Score the lit patch, not the lens. A mast just behind the
            // camera can still put a broad highlight in the driver's lane.
            const bool road = lamp.mastHeight > 0;
            const float height = road ? lamp.mastHeight : lamp.radius * .45f;
            const V3 patch = lamp.p + lamp.direction * (height / std::max(.65f, -lamp.direction.z));
            const V3 relative = patch - driver;
            const float distance = len(relative.xy());
            const float grade = .09f * distance;
            const float deck = 1 - smooth(2.f + grade, 5.f + grade, std::abs(relative.z));
            if (deck <= 0) continue;
            const V3 ray = patch - lens.p;
            const float radius = lamp.radius * .55f;
            const float area = radius * radius;
            const float visibility = smooth(-.1f, .65f, (dot(ray, view) + radius) / std::max(1.f, len(ray)));
            const float footprint = area / (area + len2(patch - ahead));
            const float score = deck * footprint * (.22f + .78f * visibility) * std::sqrt(lamp.power);
            if (road) {
                roads.consider(lamp, score);
            } else {
                // Preserve colored signs among the numerous white doors.
                const int red = lamp.color >> 16, green = (lamp.color >> 8) & 255, blue = lamp.color & 255;
                const int chroma = std::max({red,green,blue}) - std::min({red,green,blue});
                signs.consider(lamp, score * (1 + .6f * chroma / 255));
            }
        }
        // In daylight street lamps and signs glow, but no longer color the road.
        roads.commit(dt, 1.f - day);
        signs.commit(dt, 1.f - day * (1.f - room)); // Those of a garage burn all day for whoever is inside.
    }
};

} // namespace

TUniquePtr<Lighting> createLighting(AActor* owner, UCameraComponent* camera, Quality quality) {
    return MakeUnique<NightLighting>(owner, camera, quality);
}

} // namespace night::host

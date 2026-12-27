#pragma once

#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionVectorParameter.h"

inline bool BuildPostEffect(UMaterial* Material,const TCHAR* Description,
                            std::initializer_list<std::pair<const TCHAR*,ESceneTextureId>> Sources,
                            std::initializer_list<const TCHAR*> Vectors,const TCHAR* Code) {
    using Editor = UMaterialEditingLibrary;
    Material->PreEditChange(nullptr);
    Editor::DeleteAllMaterialExpressions(Material);
    Material->MaterialDomain = MD_PostProcess;
    Material->BlendableLocation = BL_SceneColorAfterTonemapping;
    Material->BlendMode = BLEND_Opaque;
    Material->SetShadingModel(MSM_Unlit);

    auto* Blur = CastChecked<UMaterialExpressionCustom>(
        Editor::CreateMaterialExpression(Material, UMaterialExpressionCustom::StaticClass()));
    Blur->Description = Description;
    Blur->OutputType = CMOT_Float3;
    Blur->Inputs.Reset();
    for (const auto& [Name,Id]:Sources) {
        auto* Scene = CastChecked<UMaterialExpressionSceneTexture>(
            Editor::CreateMaterialExpression(Material, UMaterialExpressionSceneTexture::StaticClass()));
        Scene->SceneTextureId = Id;
        FCustomInput& Input = Blur->Inputs.AddDefaulted_GetRef();
        Input.InputName = Name;
        Input.Input.Connect(0, Scene);
    }
    for (const TCHAR* Name : Vectors) {
        auto* Parameter = CastChecked<UMaterialExpressionVectorParameter>(
            Editor::CreateMaterialExpression(Material, UMaterialExpressionVectorParameter::StaticClass()));
        Parameter->ParameterName = Name;
        Parameter->DefaultValue = FLinearColor::Transparent;
        FCustomInput& Input = Blur->Inputs.AddDefaulted_GetRef();
        Input.InputName = Name;
        Input.Input.Connect(5, Parameter); // RGBA, including panel height or the fourth pane.
    }

    Blur->Code = Code;
    if (!Editor::ConnectMaterialProperty(Blur, TEXT(""), MP_EmissiveColor)) return false;
    Editor::LayoutMaterialExpressions(Material);
    const TArray<FString> Errors = Editor::RecompileMaterial(Material);
    for (const FString& Error : Errors) {
        UE_LOG(LogTemp, Error, TEXT("%s: %s"), *Material->GetName(), *Error);
    }
    return Errors.IsEmpty();
}

inline bool BuildFrost(UMaterial* Material) {
    return BuildPostEffect(Material,TEXT("Frosted panels"),{{TEXT("FrostSource"),PPI_PostProcessInput0}},
        {TEXT("Frost0"),TEXT("Frost1"),TEXT("Frost2"),TEXT("Frost3"),TEXT("FrostRadii"),TEXT("FrostStrength")},
        TEXT(R"hlsl(
#if POST_PROCESS_MATERIAL
float2 sizePx = PostProcessOutput_ViewportSize.xy;
float2 pixel = GetPixelPosition(Parameters);
float shortSide = min(sizePx.x, sizePx.y);
float4 panels[4] = {Frost0, Frost1, Frost2, Frost3};
float edge = 1.0, strength = 0.0;
[unroll] for (int i = 0; i < 4; ++i)
{
    float4 panel = panels[i];
    float2 extent = 0.5 * panel.zw * sizePx;
    float radius = clamp(FrostRadii[i] * shortSide, 0.0, min(extent.x, extent.y));
    float2 q = abs(pixel - panel.xy * sizePx - extent) - extent + radius;
    float sd = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radius;
    if (sd < edge) { edge = sd; strength = FrostStrength[i]; }
}
[branch] if (edge >= 0.0 || strength <= 0.0) return FrostSource.rgb;

// Fetch uses input texels and clamps to the active view inside the scene texture.
float2 inputPx = GetSceneTextureViewSize(FrostSource.ID).xy;
float2 sigma = (0.006 * shortSide) * inputPx / sizePx;
// Rotate a symmetric pattern per pixel, keeping the grain still between frames.
float angle = 3.14159265 * InterleavedGradientNoise(pixel, 0.0);
float2 axis = float2(cos(angle), sin(angle));
float3 sum = 0.0;
[unroll] for (int tap = 0; tap < 8; ++tap)
{
    // Equal probability rings of a Gaussian, spaced by the golden ratio of a half turn.
    float ring = sqrt(-2.0 * log(1.0 - (tap + 0.5) / 8.0));
    float2 offset = axis * ring * sigma;
    sum += FrostSource.Fetch(offset).rgb + FrostSource.Fetch(-offset).rgb;
    axis = -0.36237489 * axis + 0.93203242 * float2(-axis.y, axis.x);
}
return lerp(FrostSource.rgb, sum / 16.0, strength * saturate(-edge));
#else
return FrostSource.rgb;
#endif
)hlsl"));
}

inline bool BuildRoadMotion(UMaterial* Material) {
    return BuildPostEffect(Material,TEXT("Road exposure"),
        {{TEXT("RoadSource"),PPI_PostProcessInput0},{TEXT("RoadSpeed"),PPI_Velocity},
         {TEXT("RoadDepth"),PPI_SceneDepth},{TEXT("VehicleDepth"),PPI_CustomDepth}},
        {TEXT("Shutter")},TEXT(R"hlsl(
#if POST_PROCESS_MATERIAL
// The cockpit, player and wheels own their silhouette, even where a spoke
// moves several times faster than the pavement. Depth is in centimeters.
float depth = RoadDepth.r;
float mask = VehicleDepth.r;
// Fade beyond the driver's hands, before the road enters the bumper view.
float nearFade = smoothstep(75.0, 120.0, depth);
[branch] if (nearFade <= 0.0 || depth > 22000.0 ||
    (mask > 0.0 && mask < depth + 5.0)) return RoadSource.rgb;

// Unreal supplies current minus previous position in clip space, including
// camera movement on static scenery. Use the actual viewport of each input.
float2 motion = RoadSpeed.xy * float2(0.5,-0.5) * Shutter.x;
float2 pixels = GetSceneTextureViewSize(RoadSource.ID).xy;
float span = length(motion * pixels);
[branch] if (span < 0.7) return RoadSource.rgb;
motion *= min(1.0, Shutter.y * pixels.y / span);
float2 guard = GetSceneTextureViewSize(VehicleDepth.ID).xy;
float3 sum = RoadSource.rgb;
float weight = 1.0;
[unroll] for (int i = 1; i <= 4; ++i) {
    float2 uv = motion * (float(i) * 0.125);
    [unroll] for (int side = -1; side <= 1; side += 2) {
        float2 offset = uv * float(side);
        float other = VehicleDepth.Fetch(offset * guard).r;
        float w = (other > 0.0 && other < 30000.0) ? 0.0 : 1.0 - 0.12 * float(i);
        sum += RoadSource.Fetch(offset * pixels).rgb * w;
        weight += w;
    }
}
return lerp(RoadSource.rgb, sum / weight, nearFade * smoothstep(0.7, 2.0, span));
#else
return RoadSource.rgb;
#endif
)hlsl"));
}

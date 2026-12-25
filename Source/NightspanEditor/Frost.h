#pragma once

#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionVectorParameter.h"

inline bool BuildFrost(UMaterial* Material) {
    using Editor = UMaterialEditingLibrary;
    Material->PreEditChange(nullptr);
    Editor::DeleteAllMaterialExpressions(Material);
    Material->MaterialDomain = MD_PostProcess;
    Material->BlendableLocation = BL_SceneColorAfterTonemapping;
    Material->BlendMode = BLEND_Opaque;
    Material->SetShadingModel(MSM_Unlit);

    auto* Scene = CastChecked<UMaterialExpressionSceneTexture>(
        Editor::CreateMaterialExpression(Material, UMaterialExpressionSceneTexture::StaticClass()));
    Scene->SceneTextureId = PPI_PostProcessInput0;
    auto* Blur = CastChecked<UMaterialExpressionCustom>(
        Editor::CreateMaterialExpression(Material, UMaterialExpressionCustom::StaticClass()));
    Blur->Description = TEXT("Frosted panels");
    Blur->OutputType = CMOT_Float3;
    Blur->Inputs[0].InputName = TEXT("FrostSource");
    Blur->Inputs[0].Input.Connect(0, Scene);
    for (const TCHAR* Name : {TEXT("Frost0"), TEXT("Frost1"), TEXT("Frost2"), TEXT("Frost3"), TEXT("FrostRadii"), TEXT("FrostStrength")}) {
        auto* Parameter = CastChecked<UMaterialExpressionVectorParameter>(
            Editor::CreateMaterialExpression(Material, UMaterialExpressionVectorParameter::StaticClass()));
        Parameter->ParameterName = Name;
        Parameter->DefaultValue = FLinearColor::Transparent;
        FCustomInput& Input = Blur->Inputs.AddDefaulted_GetRef();
        Input.InputName = Name;
        Input.Input.Connect(5, Parameter); // RGBA, including panel height or the fourth pane.
    }

    Blur->Code = TEXT(R"hlsl(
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
)hlsl");
    if (!Editor::ConnectMaterialProperty(Blur, TEXT(""), MP_EmissiveColor)) return false;
    Editor::LayoutMaterialExpressions(Material);
    const TArray<FString> Errors = Editor::RecompileMaterial(Material);
    for (const FString& Error : Errors) {
        UE_LOG(LogTemp, Error, TEXT("%s: %s"), *Material->GetName(), *Error);
    }
    return Errors.IsEmpty();
}

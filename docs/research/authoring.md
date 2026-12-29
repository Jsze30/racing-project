# Rebuilding city materials from source

[The Mac build script](../../Tools/Build/mac.sh) builds the editor target, runs the [AuthorCity commandlet](../../Source/NightspanEditor/AuthorCityCommandlet.cpp) and then cooks and packages The Racing Project.
The runtime builds Port Sable from the C++ road network, lots and vehicle geometry.
The public checkout contains the generators and source art.
The commandlet regenerates textures and materials under `/Game/Generated` before cooking.

## Building on Mac

Use the [tested toolchain](release.md) and run this from the project root for a local Development app.

```sh
./Tools/Build/mac.sh Development
```

For the local release build, use `Shipping` in place of `Development`, followed by `./Tools/Build/mac.sh Dmg`.
The commandlet requires Metal even when rendering offscreen.
Epic's [RecompileMaterial](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Editor/MaterialEditor/UMaterialEditingLibrary/RecompileMaterial) applies graph edits but cannot compile shaders with `-nullrhi` or without `-AllowCommandletRendering`.
Return nonzero from `Main` on failed creation, connection, compilation or save so the [Mac cook](https://dev.epicgames.com/documentation/en-us/unreal-engine/cooking-content-in-unreal-engine) only sees complete packages.

## Inputs to the cook

The seven [surface sets](../sources/surfaces.md) each supply color, normal and grayscale roughness maps.
The commandlet also loads the [letter mask](../sources/type.md), [advertising art](../sources/campaigns.md), [interiors](../sources/interiors.md) and [foliage](../sources/foliage.md).
It checks texture compilation and builds one material per surface plus the low-beam light function.
The runtime sets paint colors on vehicle geometry and uses the same finish on deployed aero parts.

[DefaultEngine.ini](../../Config/DefaultEngine.ini) starts `/Engine/Maps/Entry` with `NightspanGameMode`.
[DefaultGame.ini](../../Config/DefaultGame.ini) cooks that map and the generated assets, and stages the audio and type directories.
The game constructs streamed meshes as the driver moves through the city.

## Other authoring approaches considered

These notes describe a static mesh and procedural texture workflow considered during design.
The current build instead uses the input assets and runtime geometry described above.

- Generate seamless 1K road and 512 px facade tiles from periodic noise and original masks, sampling across wrapped edges when deriving tangent normals from height.
  Use `CreatePackage` and `NewObject<UTexture2D>` with `RF_Public | RF_Standalone` for one persistent texture per package.
  Between `PreEditChange(nullptr)` and `PostEditChange()`, call [`Source.Init(W, H, 1, 1, TSF_BGRA8, Bytes)`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/FTextureSource/Init), set both address modes to `TA_Wrap`, enable mip generation and set `SRGB` explicitly.
- Use [IAssetTools::CreateAsset](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Developer/AssetTools/IAssetTools) with `UMaterialFactoryNew` for opaque road and facade parents.
  Use [UMaterialEditingLibrary](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Editor/MaterialEditor/UMaterialEditingLibrary) methods `CreateMaterialExpression`, `ConnectMaterialExpressions` and `ConnectMaterialProperty`.
  Feed UV0 from `UMaterialExpressionTextureCoordinate` through a tiling scalar into each `UMaterialExpressionTextureSampleParameter2D`, with a matching generated default texture.
  [Substrate](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-substrate-materials-in-unreal-engine) accepts these conventional root inputs at compile time.

| Tile | [Compression](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/TextureCompressionSettings) / sRGB | [Sampler](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/EMaterialSamplerType) | [Material inputs](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/EMaterialProperty) |
| --- | --- | --- | --- |
| Albedo | `TC_Default` / on | `SAMPLERTYPE_Color` | RGB to `MP_BaseColor` |
| Tangent normal | `TC_Normalmap` / off | `SAMPLERTYPE_Normal` | Decoded RGB to `MP_Normal` |
| Packed masks | `TC_Masks` / off | `SAMPLERTYPE_Masks` | R to `MP_AmbientOcclusion`, G to `MP_Roughness`, B to `MP_Metallic`, facade A for lit windows |

- Write UVs and colors per mesh corner with [FMeshDescriptionBuilder](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/MeshConversion/FMeshDescriptionBuilder) methods `SetInstanceUV` and `SetInstanceColor`.
  Use `UMaterialExpressionVertexColor` red as wetness, initialized to zero, to lower road roughness and blend the normal toward (0, 0, 1).
- On each [instanced mesh component](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UInstancedStaticMeshComponent), call `SetNumCustomDataFloats(1)` before adding bays, then `SetCustomDataValue(Index, 0, Brightness, IsLast)` for the batch.
  Route [PerInstanceCustomData](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UMaterialExpressionPerInstanceCu-) index 0 through [VertexInterpolator](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UMaterialExpressionVertexInterpo-) and multiply by window alpha and an HDR tint for `MP_EmissiveColor`.
  This lets bays share one material instance.
- Call `SetMaterialUsage` for [`MATUSAGE_InstancedStaticMeshes`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/EMaterialUsage) on instanced parents, then require an empty `RecompileMaterial` error array.
  Set [UMaterialInstanceConstantFactoryNew::InitialParent](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Editor/UnrealEd/UMaterialInstanceConstantFactory-) before creating variants with `CreateAsset`.
  Check `GetTextureParameterNames` before `SetMaterialInstanceTextureParameterValue` because the setter skips name validation, then call `UpdateMaterialInstance`.


## Source assets

Keep engine files and generated packages out of the public checkout.
Use the [source records](../sources/) for the provenance of each asset family.

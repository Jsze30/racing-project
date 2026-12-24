# Rebuilding city materials from source

Pin UE 5.9 and build a project-specific [C++ commandlet](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UCommandlet) in an Editor module on the 48 GB Mac.
Keep seeds, surface recipes and original generators in Git, then rebuild textures, materials, meshes and a startup map under `/Game/Generated` in a clean build workspace.
This avoids hand-made binary templates and gives direct access to texture source pixels, at the cost of compiling an Editor target.

## Two unattended processes

Use the Mac editor executable for `$EDITOR_BIN` and an absolute project file for `$UPROJECT`.
These are proposed invocations for a future `UAuthorCityCommandlet`, unverified on hardware.

```sh
"$EDITOR_BIN" "$UPROJECT" -run=AuthorCity -unattended -nop4 -AllowCommandletRendering -stdout &&
"$EDITOR_BIN" "$UPROJECT" -run=cook -targetplatform=Mac -map=/Game/Generated/City -unattended -nop4 -stdout
```

**The first process needs Metal.**
Epic's [RecompileMaterial](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Editor/MaterialEditor/UMaterialEditingLibrary/RecompileMaterial) applies graph edits but cannot compile shaders with `-nullrhi` or without `-AllowCommandletRendering`.
Return nonzero from `Main` on failed creation, connection, compilation or save so the [Mac cook](https://dev.epicgames.com/documentation/en-us/unreal-engine/cooking-content-in-unreal-engine) only sees complete packages.

## Author in dependency order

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

## Keep assets reachable

Match [static mesh](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UStaticMesh) material slots to polygon groups, assign instances with `SetMaterial` and call `BuildFromMeshDescriptions` with [`bCommitMeshDescription=true`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UStaticMesh/FBuildMeshDescriptionsParams).
Register manually created assets once with [FAssetRegistryModule::AssetCreated](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/AssetRegistry/FAssetRegistryModule), mark all changed packages dirty and [finish compilation](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/FAssetCompilingManager).
Convert each package name to a filename with [FPackageName::LongPackageNameToFilename](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/CoreUObject/FPackageName) and `GetAssetPackageExtension()`, then check [UPackage::SavePackage](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/CoreUObject/UPackage/SavePackage).
Create the startup world with [UWorld::CreateWorld](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UWorld), place the generated actors and call [UEditorLoadingAndSavingUtils::SaveMap](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Editor/UnrealEd/UEditorLoadingAndSavingUtils) with `/Game/Generated/City`.

Set [GameDefaultMap](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/EngineSettings/UGameMapsSettings) to `/Game/Generated/City.City`.
Keep [hard references](https://dev.epicgames.com/documentation/en-us/unreal-engine/referencing-assets-in-unreal-engine) local to each streamed cell, from component to mesh to material instance to parent and textures.
For paint variants selected by runtime strings, add only `/Game/Generated/Paint` to [DirectoriesToAlwaysCook](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Developer/DeveloperToolSettings/UProjectPackagingSettings) and load by object path such as `/Game/Generated/Paint/MI_Red.MI_Red`.

## Alternatives and rights

UE 5.8's experimental [Python API](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/MaterialEditingLibrary) supports `create_material_expression`, `connect_material_expressions`, `connect_material_property` and `recompile_material` via [`-run=pythonscript -script=...`](https://dev.epicgames.com/documentation/en-us/unreal-engine/scripting-the-unreal-editor-using-python) for quick graph iteration.
Borrow only the factory and parent assignment pattern from this [MIT example](https://github.com/mamoniem/UnrealEditorPythonScripts/blob/44f8934ec33d66a9f326025abc6b67cbe2d78653/Materials/CreateInstancesOfSelectedMaterial.py) ([license](https://github.com/mamoniem/UnrealEditorPythonScripts/blob/44f8934ec33d66a9f326025abc6b67cbe2d78653/LICENSE)), replacing editor selection with seeded recipes.
Write all project code, graphs and pixels from scratch, keep Epic code and tools out of the public checkout and ship only cooked game content and permitted runtime binaries under the [Unreal EULA](https://www.unrealengine.com/eula/unreal).

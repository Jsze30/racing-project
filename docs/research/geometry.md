# Vehicle geometry from Blender to Unreal

Export one GLB per rigid part from Blender 5.3.1 and cook movable static meshes in UE 5.9.
This preserves wheel pivots, allows mesh reuse and keeps parsing off the driving thread.
Use [FBX](https://dev.epicgames.com/documentation/en-us/unreal-engine/fbx-static-mesh-pipeline-in-unreal-engine) only if a rig needs it, since Epic targets FBX 2020.2 and warns about version differences.

## Scale and motion

- Set Blender to Metric with unit scale 1 and model in meters with the nose along -Y, right along -X and roof along +Z.
  Blender's [axis conversion](https://github.com/blender/blender/blob/v5.3.1/scripts/addons_core/io_scene_gltf2/blender/exp/primitive_extract.py#L102-L105) writes `(x,z,-y)` in [glTF meters](https://github.com/KhronosGroup/glTF/blob/748284ce8a88a147e7369ac404963d561a80b44f/specification/2.0/Specification.adoc#L746-L754).
  The required result in [Unreal axes](https://dev.epicgames.com/documentation/en-us/unreal-engine/coordinate-system-and-spaces-in-unreal-engine) and [centimeters](https://dev.epicgames.com/documentation/en-us/unreal-engine/units-of-measurement-in-unreal-engine) is `100 × (-y,-x,z)` from Blender, with +X forward, +Y right and +Z up.
- Put the body origin on the ground halfway between axles at design ride height, keeping the physics center of mass independent.
  Export each wheel at the origin around its [hub center](https://dev.epicgames.com/documentation/en-us/unreal-engine/vehicle-art-setup-in-unreal-engine) with rotation applied and scale `(1,1,1)`.
  Drive suspension, steering and local Y spin from [handling](handling.md), with calipers outside the spinning part.
- For the [coupe](vehicles.md), expect front hubs at `(130, ±80, 33.5)` cm and rear hubs at `(-130, ±80, 35)` cm, with negative Y on the left.
  Check an asymmetric right mirror, a full wheel revolution and tire clearance at full lock and compression before exporting the fleet.

## Unattended build

Once the project exporter exists, run it headlessly with [exception handling](https://github.com/blender/blender/blob/v5.3.1/source/creator/creator_args.cc#L2858-L2866) enabled.

```sh
/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup coupe.blend --python-exit-code 1 --python export_vehicle.py
```

- Select only the unparented part at zero translation, realize instances, triangulate before normal baking and make UV0 active.
  Call [`bpy.ops.export_scene.gltf`](https://github.com/blender/blender/blob/v5.3.1/scripts/addons_core/io_scene_gltf2/__init__.py#L446-L743) with an absolute `filepath`, `export_format='GLB'`, `export_materials='VIEWPORT'` and `export_animations=False`.
  Enable `use_selection`, `export_apply`, `export_yup`, `export_texcoords`, `export_normals` and `export_tangents`.
  [Viewport materials](https://github.com/blender/blender/blob/v5.3.1/scripts/addons_core/io_scene_gltf2/blender/exp/material/material_viewport.py#L9-L33) preserve names without embedding textures.
- Raise on cancellation or any primitive missing indices, position, UV0, normal, signed tangent or named material.
  [Tangent calculation can warn and continue](https://github.com/blender/blender/blob/v5.3.1/scripts/addons_core/io_scene_gltf2/blender/exp/primitive_extract.py#L111-L125), so a zero exit code alone is insufficient.
- In an editor commandlet call synchronous [`UInterchangeManager::ImportAsset`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/InterchangeEngine/UInterchangeManager/ImportAsset) with [`bIsAutomated` and `OverridePipelines`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/InterchangeEngine/FImportAssetParameters).
  Set the [pipeline](https://dev.epicgames.com/documentation/en-us/unreal-engine/interchange-import-reference-in-unreal-engine) scale to 1 and disable Combine Static Meshes, Import Collision, Recompute Normals and Recompute Tangents.
  Check the imported axes and size before saving, correcting any yaw once in the preset and avoiding a second meter conversion.
  Bind original shaders by [imported slot name](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/FStaticMaterial) on every import and reject missing or duplicate names.

## C++ fallback

For procedural previews, use [GLTFCore](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/GLTFCore) and [`FFileReader`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/GLTFCore/FFileReader) with GLB in memory or separate `.gltf` and `.bin` for inspection.
Keep split vertices at UV seams, sharp edges and tangent sign changes.
For raw glTF positions use `100 × (z,-x,y)` only if the reader has not converted them.
Reconstruct the [source bitangent](https://github.com/KhronosGroup/glTF/blob/748284ce8a88a147e7369ac404963d561a80b44f/specification/2.0/Specification.adoc#L1824-L1828) as `B = tangent.w × cross(N,T)` and transform all three directions without scaling.
Set [`bFlipTangentY`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/ProceduralMeshComponent/FProcMeshTangent) when `dot(B,cross(N,T)) < 0` in Unreal space.
Check winding with a single-sided panel and mirrored UVs under a moving strip light.
Call [`CreateMeshSection_LinearColor`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/ProceduralMeshComponent/UProceduralMeshComponent) once per material with collision off, then move components without rebuilding buffers.
Epic marks this component experimental, so keep cooked meshes for production.

## Initial rendering budget

Allow four body sections for paint, trim, glass and lamps, one per wheel using a tire and rim mask, and up to four separate calipers.
Budget up to 12 draws for the chase coupe and one opaque atlas draw per distant car across the main color passes before batching.
Count depth, shadow and reflection passes separately.
Compare [`stat RHI`](https://dev.epicgames.com/documentation/en-us/unreal-engine/guidelines-for-optimizing-rendering-for-realtime-in-unreal-engine) and frame time with and without the fleet on both [Mac targets](rendering.md).
Neither the import round trip nor frame rates have been measured.

## Public repository

Use the installed [Apache-2.0 exporter](https://github.com/KhronosGroup/glTF-Blender-IO/blob/main/LICENSE.txt) and Epic APIs without vendoring either.
Publish original meshes and materials with provenance, keep published Blender Python tools separately [GPL-compatible](https://www.blender.org/about/license/) and exclude [Epic engine code and tools](https://www.unrealengine.com/eula/unreal).

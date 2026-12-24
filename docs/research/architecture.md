# City architecture at driving speed

Generate buildings in the editor from the road network, then stream finished meshes and instances through World Partition.
Use [Epic’s City Sample PCG breakdown](https://dev.epicgames.com/documentation/unreal-engine/city-sample-pcg-for-unreal-engine?lang=en-US) as a workflow reference only.

## Shape the skyline from the road

- Frame a split-crown tower between bridge pylons, hide it behind a low market street, then reveal it again at the tunnel exit so drivers can orient themselves.
- Start with market blocks of 4 to 8 floors, office towers of 25 to 50 floors set back above podiums and a low freight waterfront with crane silhouettes.
- Reserve road, ramp, portal and intersection sight lines before placing lots, then step heights down toward the water and leave narrow remnants as service yards.
- Use [Geometry Script](https://dev.epicgames.com/documentation/en-us/unreal-engine/geometry-scripting-reference-in-unreal-engine) `Polygons Difference` and `Polygons Offset` for exclusions and setbacks, `Append Simple Extrude Polygon` for simple footprints and `Create New Static Mesh Asset From Mesh` to bake shells.
- Seed each lot independently so editing a storefront leaves neighboring buildings and their lit windows unchanged.

## Build detail where drivers see it

- Use [PCG shape grammar](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-shape-grammar-with-pcg-in-unreal-engine) to duplicate floor cross-sections, split each frontage with `Spline to Segment` and fit fixed 3 m bays with `Subdivide Segment`.
- Reserve corners and doors first, stretch only blank infill, and align mullions, balcony stacks and utility risers vertically.
- Model recessed shops, shutters, sign brackets and lit ceilings at curb height, including upper floors alongside elevated roads.
- Assign each shop one fictional tenant so its fascia, projecting blade sign and delivery entrance share a wordmark, then keep ad panels outside traffic signal sight lines.
- Run [PCG](https://dev.epicgames.com/documentation/en-us/unreal-engine/procedural-content-generation-framework-node-reference-in-unreal-engine) `Spline Sampler` along curbs, subtract crossings and driveways with `Difference`, then use `Bounds Modifier`, `Self Pruning` and `Static Mesh Spawner` for lamps, cabinets and bollards.
- Group repeated bays by mesh and material within each cell, passing room, blind and occupancy variations through [Per Instance Custom Data](https://dev.epicgames.com/documentation/en-us/unreal-engine/instanced-static-mesh-component-in-unreal-engine).
- At distance, replace room depth and lettering with filtered emissive masks on [HLOD proxies](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-hierarchical-level-of-detail-in-unreal-engine), preserving crown shapes and average window brightness across transitions.

## Open references and original work

Borrow techniques only and publish our own geometry, shaders, lettering, fictional brands and textures.

| Reference and license | Useful idea and limit |
| --- | --- |
| [UE5 Procedural Building](https://github.com/bendemott/UE5-Procedural-Building#performance) · [MIT](https://github.com/bendemott/UE5-Procedural-Building/blob/main/LICENSE) | Study seeded mesh assembly, but avoid its UE 5.0.3 full rebuilds and expensive UV assignment. |
| [CyberPunkProceduralBuildingsThreeJS](https://github.com/achrefelouafi/CyberPunkProceduralBuildingsThreeJS/tree/main/src/gen) · [MIT](https://github.com/achrefelouafi/CyberPunkProceduralBuildingsThreeJS/blob/main/LICENSE) | Study how props attach to facades and roofs, leaving out its separately licensed fonts and textures. |
| [Three-Fenestra](https://github.com/codedgar/three-fenestra) · [MIT](https://github.com/codedgar/three-fenestra/blob/master/LICENSE) | Simulate depth on opaque window panels with parallax room atlases and separate blinds, accepting that prelit interiors cannot react to headlights. |
| [MSDF Atlas Gen](https://github.com/Chlumsky/msdf-atlas-gen) · [MIT](https://github.com/Chlumsky/msdf-atlas-gen/blob/master/LICENSE.txt) | Export only original glyphs and JSON metrics offline, then batch sign faces and [sample distance data in linear space](https://github.com/Chlumsky/msdfgen#using-a-multi-channel-distance-field). |

## Night rendering on Mac

Keep directional signs steady and legible against darker storefronts, limit [bloom and exposure swings](https://dev.epicgames.com/documentation/en-us/unreal-engine/post-process-effects-in-unreal-engine) and give wet asphalt broken patches of low roughness.
Use a few short-range lights for pavement spill because [tiny bright emitters can introduce Lumen noise](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-the-emissive-material-input-in-unreal-engine).

- **8 GB M3, 30 FPS target** - Start with conventional LODs, no Lumen, [reflection captures and selective screen-space reflections](https://dev.epicgames.com/documentation/en-us/unreal-engine/reflections-environment-in-unreal-engine), accepting loss of off-screen dynamic detail.
- **48 GB M5 Pro, 60 FPS target** - Profile [software Lumen GI with screen-space reflections](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine) before enabling Lumen reflections, excluding small trim from distance fields.

[Epic’s UE 5.8 Mac requirements](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine?application_version=5.8) list 16 GB minimum for development, beta Nanite and virtual shadow maps, and experimental hardware Lumen.
Both targets are unverified until packaged builds sustain 33.3 ms and 16.7 ms respectively on the same bridge-to-market drive without memory pressure, streaming hitches or flickering signs.

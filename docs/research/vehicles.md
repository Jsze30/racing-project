# Original vehicles for night driving

Start with the mid-engine coupe and the sportbike on the same bridge and tunnel route.
Hand-model each silhouette in Blender and generate repeated mechanical parts from shared dimensions.
This keeps control over moving reflections, rider fit and suspension clearance while letting artists change rim sizes without rebuilding wheels.

## What to borrow

| Source | Useful reference | Limit |
| --- | --- | --- |
| [Kenney Car Kit](https://kenney.nl/assets/car-kit) and [AliceCassie's motorcycle](https://poly.pizza/m/j20srJUjpB) | CC0 silhouette references | Neither listing establishes mechanical detail or dimensions for a close camera. |
| Khronos [Clear Coat Car Paint](https://github.com/KhronosGroup/glTF-Sample-Assets/blob/6927e3f720516e33929f0361d564a2c075f4b3d2/Models/ClearCoatCarPaint/README.md) | Smooth reflections over a rough flake layer | The [model is CC0 and its metadata is CC BY 4.0](https://github.com/KhronosGroup/glTF-Sample-Assets/blob/6927e3f720516e33929f0361d564a2c075f4b3d2/Models/ClearCoatCarPaint/LICENSE.md). |
| Khronos [Car Concept](https://github.com/KhronosGroup/glTF-Sample-Assets/blob/6927e3f720516e33929f0361d564a2c075f4b3d2/Models/CarConcept/README.md) | Tiled tread normals and occlusion baked with doors open | Despite a public-domain starting mesh, the [published conversion](https://github.com/KhronosGroup/glTF-Sample-Assets/blob/6927e3f720516e33929f0361d564a2c075f4b3d2/Models/CarConcept/LICENSE.md) requires attribution and excludes logo rights. |

[CC0](https://creativecommons.org/publicdomain/zero/1.0/) permits redistribution but leaves trademarks untouched.
Publish only original meshes, node graphs, textures, tire lettering and instrument graphics, with author and license recorded per asset.
Keep game extracts, traced bodywork, real badges, sample files and vendor code out of the repository.

## Proposed dimensions

Use [car specifications](https://www.lamborghini.com/original/DAM/lamborghini/facelift_2019/model_detail/revuelto/2024/brochure/REVUELTO_DIGITAL_BROCHURE_EN_2024.pdf#page=32) and [bike specifications](https://www.yamahamotorsports.com/models/yzf-r1/specs) only to check scale.
All values below are original starting dimensions in millimeters, excluding mirrors.
Match the coupe's 1600 mm track and axle spacing to the [handling proposal](handling.md) and the sportbike's axle spacing to the [braking example](bikes.md).

| Vehicle | Length × width × height | Wheelbase | Front and rear tire radii | Distinguishing shapes |
| --- | --- | --- | --- | --- |
| Mid-engine coupe | 4480 × 1960 × 1170 | 2600 | 335, 350 | Short nose, hollow rear buttresses, inset twin tail slots |
| Front-engine GT | 4770 × 1930 × 1280 | 2840 | 345, 355 | Long hood, rearward cabin, lamps tucked under a rolled deck edge |
| Electric fastback | 4860 × 1990 × 1360 | 3020 | 360, 360 | Forward canopy, deep battery sills, floating rear wheel covers |
| Sportbike | 2050 × 735 × 1130 | 1440 | 300, 320 | Curved tank, exposed headers, upswept hollow tail |
| Electric sportbike | 2140 × 775 × 1160 | 1490 | 305, 330 | Ribbed battery case, open waist, belt drive, split tail fins |

## Geometry and motion

- Set axle centers, seat, controls and full suspension travel before shaping panels.
  Build mirrored subdivision surfaces and sweep a reflected strip light across each fender to catch dents before cutting seams and beveling edges.
- Revolve separate tire and rim profiles, with rounded bike shoulders for lean.
  Use Blender's [Instance on Points](https://docs.blender.org/manual/en/5.0/modeling/geometry_nodes/instances/instance_on_points.html) for spokes, fasteners and disc vents around concentric rings.
- Follow [Epic's vehicle setup](https://dev.epicgames.com/documentation/en-us/unreal-engine/vehicle-art-setup-in-unreal-engine) with +X forward, +Z up, centered wheel joints and measured outer radii in centimeters.
  Spin discs with hubs and attach calipers to the uprights, fork lowers or rear swingarm.
  Use simulated chassis pitch, fork compression and swingarm rotation so braking reads through the wheel gaps.
- Model wheel wells, control arms, undertrays and diffuser channels visible over crests.
  Give combustion vehicles heat shields and exhaust routing, and give electric vehicles battery guards and cooling lines.
  Fit the rider's hands, knees and boots through full steering lock and lean before closing the fairings.

## Night detail and cost

Use [UE Clear Coat](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-dual-normals-with-clear-coat-in-unreal-engine) with a smooth top normal and subtle flake noise underneath.
Start with coat roughness 0.10 and base roughness 0.35, fading flakes before they shimmer in motion.
Recess reflectors behind lenses and give running, brake, reverse and turn lights separate [emissive masks](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-the-emissive-material-input-in-unreal-engine).
Use [spotlights](https://dev.epicgames.com/documentation/en-us/unreal-engine/spot-lights-in-unreal-engine) for the player's road beams and reserve additional beams for nearby traffic.

Keep working instruments, switchgear and stitched grips in cockpit view, and preserve tire shoulders, rear vents and lamp depth in chase view.
For [lower detail meshes](https://dev.epicgames.com/documentation/en-us/unreal-engine/skeletal-mesh-lods-in-unreal-engine), bake tread and bolts into normals, simplify interiors and retain brake signals and wheel motion.
Profile the 8 GB M3 at 30 FPS with single-normal paint and emissive distant traffic before budgeting dual normals and more local beams for the 48 GB M5 Pro at 60 FPS.
Both frame rates are unverified targets.

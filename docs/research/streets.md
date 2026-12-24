# Reading the road at night

Make lane position, the next exit and a braking vehicle readable with bloom and screen space reflections disabled.
Use the [city's divided bypass](city.md) and [Mac presets](rendering.md) as the baseline.
The material and camera values below are starting points for the game.

## Paint and exit signs

- Follow [MUTCD §§3A.03-04](https://mutcd.fhwa.dot.gov/pdfs/11th_Editionr1/part3r1.pdf#page=2) for right-hand traffic.
  Use 15 cm white lines between lanes and on the right edge, with yellow separating opposing traffic or marking the left edge of a divided road.
  Use 3.05 m dashes with 9.14 m gaps between through lanes and 0.61 m dashes with 1.22 m gaps through complex junctions.
  Beside an added exit lane use 0.91 m dashes with 2.74 m gaps, doubling the width to 30 cm where a [through lane becomes exit-only](https://mutcd.fhwa.dot.gov/pdfs/11th_Editionr1/part3r1.pdf#page=12).
- Bake distance along the road and lateral offset into pavement UVs, preserving dash phase across streamed sections.
  Filter stripe edges over one pixel using screen derivatives and fade small chips before they shimmer.
  Keep stop bars and turn arrows in a separate original junction mask.
- At 960 internal pixels across and a 90° horizontal field of view, a 50 cm letter facing the camera at [167 m](experience.md) spans only 1.4 pixels vertically.
  Put a 3 m wide arrow over the correct lane for the first warning, repeat the district name closer and light overhead panels beyond the reach of low beams.

## Headlamp return

[FHWA's sign guidance](https://highways.dot.gov/safety/other/visibility/workshops-nighttime-visibility-traffic-signs-summary-workshop-findings-7) ties brightness to the incoming beam, sign orientation and driver position.
Pass the player lamp positions, aim and driver eye point through a [Material Parameter Collection](https://dev.epicgames.com/documentation/en-us/unreal-engine/material-parameter-expressions-in-unreal-engine).
Use unit vectors L and V from the sign to the lamp and driver, keeping the eye at the seat in chase view.
Multiply each lamp's beam mask and inverse-square falloff by `saturate(dot(N,L))` for face normal N and `smoothstep(0.99863, 0.999986, dot(L,V))` for a 3° to 0.3° return cone.
Trace from the lamps to nearby panels to suppress return behind trucks or walls, then cap the summed emissive boost and tint it by the artwork to preserve dark lettering.
Use the base sign alone in the [Lumen Surface Cache](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine) via Ray Tracing Quality Switch to avoid baking the driver's view into indirect light.
Reduce ordinary paint return under water and keep high-performance edge tape brighter at forks, following [Gibbons et al.'s wet-night study](https://rosap.ntl.bts.gov/view/dot/19813).

## Wet pavement

[Measured asphalt reflections](https://files.cie.co.at/x046_2019/x046-PO187.pdf#page=6) vary with aggregate and drying time.
Separate absorbed moisture from pooled water following [Jensen et al.](https://graphics.ucsd.edu/~henrik/papers/egwr99/rendering_wet_materials_egwr99.pdf).
In one opaque, nonmetallic material, blend dry roughness 0.75 toward 0.40 when damp and multiply linear asphalt color by 0.7 at full saturation.
Use a second mask for shallow depressions away from crowns and working drains, reaching roughness 0.10 and reducing detail normal strength to 15% in pools.
Leave the road camber intact and break up long highlights with aggregate outside pools.
On M3 retain local captures and direct lamp highlights when SSR drops out, and on M5 Pro check offscreen reflections separately with Lumen GI active.

## Neon and tunnels

- Lock [Min and Max EV100](https://dev.epicgames.com/documentation/en-us/unreal-engine/auto-exposure-in-unreal-engine) to the same value while balancing the street, then allow ±0.5 EV with a road-weighted metering mask.
  Start [Standard bloom](https://dev.epicgames.com/documentation/en-us/unreal-engine/bloom-in-unreal-engine) at intensity 0.15 and threshold 2.
  If brake lamps merge or sign colors clip with bloom off, lower the offending emissive material first.
- Use the [FHWA divided tunnel example](https://highways.dot.gov/sites/fhwa.dot.gov/files/2023-05/FHWA-Lighting-Handbook_0.pdf#page=219) as a night reference from portal to portal.
  Aim for 2.5 cd/m² average pavement luminance, with average/minimum ≤2 and maximum/minimum ≤3.5.
  Sample the unmarked road in [Pixel Inspector's HDR luminance view](https://dev.epicgames.com/documentation/unreal-engine/pixel-inspector-in-unreal-engine) with headlights off.
- Carry at least a third of that average onto the [approach and departure](https://highways.dot.gov/sites/fhwa.dot.gov/files/2023-05/FHWA-Lighting-Handbook_0.pdf#page=216) for one [stopping distance](https://www.txdot.gov/content/dam/txdotoms/des/rdw/rdw.pdf#page=188), about 174 m each at 60 mph on level ground.
  Give the lower 2 m of wall at least 40% of the road's average illuminance to outline the bore.
  Use continuous fixture strips with overlapping pools of light because isolated lamps every 5 m produce 5.4 Hz at 60 mph, inside FHWA's 4-11 Hz band to avoid for over 20 seconds.

## Reuse

Use [ambientCG 025 A](https://ambientcg.com/view?id=Asphalt025A) and [025 C](https://ambientcg.com/view?id=Asphalt025C) for clean and wet comparisons, and [Poly Haven Asphalt 02](https://polyhaven.com/a/asphalt_02) for weathered aggregate at 3 m width.
Both [ambientCG](https://docs.ambientcg.com/license/) and [Poly Haven](https://polyhaven.com/license) allow CC0 texture redistribution without credit.
Keep these as references and author the public road maps, masks, symbols and shaders from scratch.
The [Unity retroreflection demo](https://github.com/owo/retroreflective_shader/tree/d1c5bee63a65f55fbede60bda5b24e80d564d0c0) uses [the Unlicense](https://github.com/owo/retroreflective_shader/blob/d1c5bee63a65f55fbede60bda5b24e80d564d0c0/LICENSE) and serves as a visual reference.
Keep its code, artwork and all paper figures out of the repository.

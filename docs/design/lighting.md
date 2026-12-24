# Lighting Port Sable after rain

From West Quay, the driver should see the dark bridge deck against the bay, warm pools under the lamps and two distinct red brake lights on a car ahead.
Treat these [Unreal renderer](../research/rendering.md) settings as provisional until measured in a packaged build.

## Sky and color reference

Use one fixed, original HDR night sky with a broad cloud opening behind the south harbor and a dimmer zenith.
Light the scene with a Movable Sky Light using the matching specified cubemap, with real-time capture off.
Balance the sky alone to 0.02 cd/m² on an upward-facing matte 18% gray card on the open quay.
Keep the southern horizon near 0.25 cd/m² and the zenith near 0.06 cd/m² before exposure.
Let the opening reflect across the water and curved roof panels to separate dark vehicles from the deck.
Use Exponential Height Fog with a 40 m start distance on Core.
On High, start fog at the camera and enable volumetric scattering.
Tune density until a black target against the horizon retains 60% of its clear-air contrast at 1 km and roughly 22% at 3 km.
Leave gaps of visible sky between the Crown prongs, bridge cables and crane booms.
White-balance the camera at 4300 K and use the same SDR sRGB output transform in every district.
Use temperature for white sources and convert the following sRGB swatches to linear RGB once before scaling emission.

| Location | Practical source | Color reference |
| --- | --- | --- |
| West Quay and Breakwater | Ferry windows, floodgate work lights | 3000 K, 5000 K |
| Crown and Lantern | Silver office windows, hotel canopies, lacquer shop tubing | 4800 K, 2700 K, `#FF6048` |
| Kiln and Helix | Crane floodlights, walkway panels, mast trim | 2400 K, 4500 K, `#54D9E8` |
| Northline and Highbank | Tunnel strips, porch lights, ridge beacon | 4000 K, 2700 K, `#FF3828` |

## Exposure and film response

Own the look in one unbound Post Process Volume and clear conflicting camera overrides.
Use Unreal's filmic tonemapper with slope 0.88, toe 0.55, shoulder 0.26, black clip 0 and white clip 0.04.
Start with neutral color grading, zero exposure compensation, local exposure contrast scales at 1 and lens flares off.
Lock histogram Min and Max EV100 at 3 while balancing fixtures, with bloom disabled.
Read scene luminance before tonemapping in Pixel Inspector, compensating for pre-exposure once if sampling raw scene color.
Enable Standard bloom at intensity 0.15 and threshold 2 only after letters, brake lenses and signal aspects separate cleanly.
Dim an overexposed source at its material before changing the shared film curve.
For driving, allow EV100 from 2.5 to 3.5 with Speed Up 1.5 and Speed Down 1 EV/s.
Weight the road between 25% and 75% of frame width and 45% and 70% of frame height most strongly.
Feather the metering mask to 5% weight at the edges, above the skyline and over the dashboard or player vehicle.
Keep one adaptation history through both portals and use no trigger that snaps exposure on a tunnel boundary.

## Fixtures and reflected color

Start the [street fixtures](streets.md#lighting-and-distance-budgets) at 14,000 lm with inverse-square falloff and use the street plan for placement, temperature and cone geometry.
Use the [roadway IES reference](../research/materials.md) to shape the vertical falloff and check the footprint along and across the lane.
Keep garage downlights at 1800 lm and 3000 K with a 30° outer half-angle.
Keep a visible lens, housing and support at each source and preserve average emitted energy in distant fixture and window masks.
Build Lantern signs from original lettering with a lit tube core, dim colored sleeve, dark backing and visible mounting brackets.
Start at 35 cd/m² on tube faces, 8 cd/m² on paper panels and 2 to 6 cd/m² in occupied windows.
Use the same linear tint and on/off state for each sign and its spill, including when the sign leaves the camera frustum.
For a sign 3 m above the pavement, aim a 6 m radius unshadowed spot down and out from the lower edge toward the nearest curb.
Start at 120 cd on axis and trim the cone to the storefront bay so the adjacent lane stays darker than the lettering.
Reject cones intersecting a wall or another deck and bake the blocked footprint into the receiving surface instead.
Keep a faint diffuse footprint in the road mesh for distant signs and crossfade that contribution against the nearby spot to avoid double lighting.
Use the wet surface's specular response for the moving highlight and keep the footprint free of mirrored text.
Drive the player's 4800 K low beams from the interpolated lamp mounts with a combined 24,000 cd peak and 90 m range.
Aim the bright region below the horizon and limit light above the cutoff so a crest or braking car interrupts the beam.
Use the [driver-eye return model](../research/streets.md#headlamp-return) for markings and [low boards](signage.md), including in chase view.
Bind running and brake masks to the same [vehicle state](../research/vehicles.md) at every distance and start with a 4:1 brake-to-running luminance ratio.
Keep signal lenses tied to the [junction clock](../research/traffic.md#junctions-and-signals) and leave dark backing visible around the active aspect.

## Water on the road

Use [Asphalt 025 A and C](../research/materials.md#cc0-sources) as dry and wet references for one original nonmetallic asphalt set.
Map a 3 m aggregate tile by cumulative road distance and lateral offset, with linear normal and packed mask textures and sRGB base color.
Store moisture and pooling separately, using broad runoff across patches and shallow depressions beside wheel tracks.
At full moisture multiply linear albedo by 0.70 and lower roughness from 0.75 to 0.40.
Blend pools toward 0.10 roughness and 15% detail normal strength while preserving the banked mesh normal.
Exclude crowns, working drain mouths and raised cover rims from pools and interrupt reflections with tar seams and worn paint.
Fade moisture over the first 20 m inside the bore and retain darker tire tracks past the sheltered threshold.
Keep rain residue on side glass and fine spray behind moving tires over pools, leaving the windshield and camera clear.
Stop spray on dry pavement and freeze particle time with the shared game clock.

## Northline portals

Mount continuous 4000 K strips along both tunnel haunches with at least 5 m clearance.
Integrate overlapping strip illumination into the road and lower wall vertex colors during mesh generation, sampling every 1 m along the bore.
Encode RGB illuminance at 2 lux per vertex color step and multiply decoded values by local diffuse reflectance divided by π for added diffuse radiance.
Use this steady contribution throughout the bore in place of a sequence of moving light allocations that could pulse at speed.
With headlights off, sample bare pavement every 5 m at lane centers and both wheel tracks from the approaching driver's view.
Target [2.5 cd/m² mean luminance](../research/streets.md#neon-and-tunnels), mean/minimum ≤2 and maximum/minimum ≤3.5.
Keep the lower 2 m of each wall at ≥40% of mean road illuminance and carry ≥0.85 cd/m² mean road luminance for 174 m beyond each portal.
Blend the approach fixtures into the strips over the last 30 m to avoid a black band at the entrance or white flare on exit.

## Packaged lighting budgets

| Resource | Core, 8 GB M3 | High, 48 GB M5 Pro |
| --- | --- | --- |
| Player shadowed spots, conventional maps | 1 combined, 512 px | Up to 2, 1024 px each |
| Road and sign light slots | 6 road, 4 sign | 12 road, 10 sign |
| Nearby traffic with light and spray | 1 vehicle | 3 vehicles |
| Reflections | Screen space reflections (SSR) 1 | SSR 3, vehicle probe and planar reflections on eligible streets |
| Cockpit rear display | 320×80, up to 15 Hz | 640×160, up to 30 Hz |
| Moon shadows | Off | On |

Both presets keep dynamic global illumination off.
The [lighting host](../../Source/Nightspan/Host/NSLighting.cpp) sets the budgets and the [scene](../../Source/Nightspan/Host/NSScene.cpp) schedules captures.

## Tuning and validation

Rank lights by deck, distance to the visible road and projected footprint, retaining incumbents until a challenger scores 20% higher.
Fade a released light out over 0.2 s before reusing its slot and keep the player allocation independent.
Use the direct light highlight when an offscreen sign drops out of SSR.
On Core GPU overruns disable SSR first, then spray and traffic beams, keeping direct sign spill, lane return and brake masks.
For memory pressure drop distant texture mips and compare a Core cook without mesh distance fields against the shared cook.
At 50 km/h follow a braking car from Lantern through Northline in cockpit and chase views, then repeat with bloom and SSR off.
Reject merged brake lenses, disappearing lane edges, light leaking through decks or a flash when a sign leaves frame.
Record [packaged p95 and peak footprint](../research/performance.md) against 33.33 ms and 4 GiB on Core or 16.67 ms and 12 GiB on High.

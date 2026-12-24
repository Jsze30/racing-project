# Night driving materials and lighting

Start with one shared road surface, an original wetness mask and a small set of reusable building materials.
The links below are publisher download pages checked on 2026-12-24 using metadata only.

## CC0 sources

| Use | Source and suggested download | What to build |
| --- | --- | --- |
| Wet asphalt | [Asphalt 025 C](https://ambientcg.com/view?id=Asphalt025C) and [025 A](https://ambientcg.com/view?id=Asphalt025A), 1K PNG ZIP, 17 MB each | Match the wet look of 025 C using 025 A and a mask that darkens the road, reduces roughness and flattens normals in puddles. |
| Glass | [Rain Droplet](https://www.texturecan.com/details/155/), 1K Maps | Use the droplet mask on close side windows, author the glass tint and reflections, and keep the driver's sightline clear. |
| Towers | [Facade 021 A](https://ambientcg.com/view?id=Facade021A), 1K PNG ZIP, 3 MB, and [Facade 011](https://ambientcg.com/view?id=Facade011), 1K PNG ZIP, 6 MB | Use opaque tiles above street level, vary lit windows by floor and model the storefronts separately. |
| Tunnels and bridge piers | [Concrete 046](https://ambientcg.com/view?id=Concrete046), 1K PNG ZIP, 15 MB | Repeat at roughly 2.4 m square and add seams and runoff at actual joints and drains. |
| Garage | [Metal Plates 001](https://ambientcg.com/view?id=MetalPlates001), 1K PNG ZIP, 13 MB, and [Road Lines 004](https://ambientcg.com/view?id=RoadLines004), 1K PNG ZIP, 4 MB | Reuse the worn steel on lift panels and the paint on parking bays, with original lettering and wayfinding. |
| Reflection references | [Night Bridge](https://polyhaven.com/a/night_bridge) and [Parking Garage](https://polyhaven.com/a/parking_garage), 1K HDR each | Compare paint and glass under warm street lamps and cool garage lights, then capture reflections in the original city so the surroundings match. |

The [asphalt](https://ambientcg.com/view?id=AsphaltSubstance003) and [facade](https://ambientcg.com/view?id=FacadeSubstance003) generators offer compiled `.sbsar` files, but their editable `.sbs` projects require supporter access.
Use the PNG packs to keep the public build independent of Substance.

## Street and garage lighting

Use Innerscene's [60° downlight](https://www.innerscene.com/tools/library/3d-parts/recessed-downlight-60-degree-beam-ies-70b2dfa3) (1 KB, 1,800 lm, 3,000 K) for garage entrances and its [Type II roadway profile](https://www.innerscene.com/tools/library/3d-parts/roadway-luminaire-type-ii-ies-74f60e2a) (7 KB, 14,000 lm) as a street reference.
Both are synthetic CC0 IES profiles.
[UE sweeps one intensity curve around an axis](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-ies-light-profiles-in-unreal-engine), so the Type II profile alone cannot preserve its asymmetric footprint.
Aim a spot along the lane and reserve [light functions](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-light-functions-in-unreal-engine) for nearby fixtures that need a precise cutoff because they add GPU work.
Use [inverse-square falloff](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-physical-lighting-units-in-unreal-engine) and compare road brightness at fixed exposure before enabling eye adaptation.

## Memory targets

On the 8 GB M3, start at 512 px for distant facades, paint and droplets, and 1K for nearby surfaces.
Keep base color in sRGB, use a normal map and [pack occlusion, roughness and metallic into linear RGB](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-texture-masks-in-unreal-engine) where needed.
At 4, 8 and 4 bits per pixel respectively, a fully resident square set with [all mip levels](https://dev.epicgames.com/documentation/en-us/unreal-engine/texture-format-support-and-settings-in-unreal-engine) costs about 2.67 MiB at 1K or 10.67 MiB at 2K.
These are estimates for those compression rates, independent of ZIP size.
On the 48 GB M5 Pro, try 2K first on the near road and garage close-ups, then check [streaming pool use](https://dev.epicgames.com/documentation/en-us/unreal-engine/texture-streaming-metrics-in-unreal-engine) and frame times on both Macs before raising limits.

## Public repository

[ambientCG](https://docs.ambientcg.com/license/), [TextureCan](https://www.texturecan.com/terms/), [Poly Haven](https://polyhaven.com/license) and [Innerscene](https://www.innerscene.com/tools/library/terms) permit redistribution of the listed CC0 assets in commercial projects without attribution.
Record each selected file's source URL, license and checksum at import, and keep site content and [separately licensed API code](https://github.com/Poly-Haven/Public-API/blob/master/LICENSE) out of the asset set.
[CC0 leaves trademark and privacy rights intact](https://creativecommons.org/publicdomain/zero/1.0/), so screen files for logos, faces and plates before publication.

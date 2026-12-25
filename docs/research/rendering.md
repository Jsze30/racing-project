# Night driving on Apple silicon

Start with native arm64, desktop deferred Metal and a fixed night sky on [UE 5.9](https://www.unrealengine.com/news/unreal-engine-5-9-is-now-available).
Build on the M5 Pro and treat the 8 GB M3 as a packaged-game experiment because [Epic's Mac requirements](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine) list 16 GB minimum and 32 GB recommended for development.
Both targets below are unmeasured.

## Starting presets

| Setting | Core (M3, 8 GB) | High (M5 Pro, 48 GB) |
| --- | --- | --- |
| Target | 30 fps, 33.33 ms | 60 fps, 16.67 ms |
| 3D image to output | 960x540 to 1280x720 | 2048x1152 to native, at most 3840x2160, and down to half of each side under load |
| Upscaling | MetalFX temporal scaler, TAAU as the fallback | The same |
| `r.DynamicGlobalIlluminationMethod` / `sg.GlobalIlluminationQuality` | 0 / 0, sky light and the [light grid](../design/lighting.md#light-of-the-surroundings) | 0 / 0, the same |
| `r.ReflectionMethod` / `sg.ReflectionQuality` / `r.SSR.Quality` | 2 / 1 / 1 | 2 / 1 / 3 |
| `sg.ShadowQuality` / `sg.TextureQuality` | 1 / 1 | 2 / 2 |

Apply [scalability groups](https://dev.epicgames.com/documentation/en-us/unreal-engine/scalability-reference-for-unreal-engine) before individual [console variables](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-console-variables-reference) and check effective values after camera and post-process overrides.
Start both with conventional shadow maps (`r.Shadow.Virtual.Enable=0`), mesh LODs and [World Partition HLODs](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-hierarchical-level-of-detail-in-unreal-engine) that preserve distant bridge silhouettes and lit windows.
Keep mesh distance fields and hardware ray tracing off, because the city is built while the game runs and has neither distance fields nor surface cards.
Hardware Lumen with lighting at the hit point works with those meshes on the M5 Pro, but not within a picture's time.
On a wet night street in Crown at 1728x1117 it takes 31 to 36 ms of GPU time per picture at the highest setting, and 24 to 27 ms for the reflections alone, against 10 to 14 ms without it.
Its diffuse light looks like that of the [light grid](../design/lighting.md#light-of-the-surroundings), which costs 0.1 to 0.2 ms.
If memory is tight, compare a dedicated core cook without distance fields against the shared cook before assuming a runtime GI switch saves that memory.

## Night lighting and fallbacks

- Author wetness masks, broken asphalt normals and clear-coat paint so streetlights produce distinct highlights even with reflections disabled.
- Use emissive fixtures at distance, short unshadowed light cones nearby and reserve moving shadows for player headlights.
- On M3, blend [sphere captures](https://dev.epicgames.com/documentation/en-us/unreal-engine/reflections-captures-in-unreal-engine) along streets and box captures in straight tunnels with screen space reflections (SSR).
  Low SSR lacks roughness-aware gloss and loses offscreen traffic, so try `r.SSR.Quality=0` first if GPU-bound and retain captures.

## Version checks

- [5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine?application_version=5.7) disables Lumen at Medium, while [5.8](https://dev.epicgames.com/documentation/unreal-engine/lumen-performance-guide-for-unreal-engine?application_version=5.8) and [5.9](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine) can use Lumen irradiance fields at Medium on supported platforms.
  Epic's 4 ms High budget is a console target.
- [5.7 added inline tracing on Mac SM6](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-7-release-notes?application_version=5.7) and [5.8 added path tracing](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-8-release-notes?application_version=5.8) with a macOS 26.4+ driver caveat.
  Keep experimental hardware Lumen and MegaLights out of both presets and evaluate beta Nanite with [virtual shadows](https://dev.epicgames.com/documentation/en-us/unreal-engine/virtual-shadow-maps-in-unreal-engine) in a separate build because moving headlights invalidate cached shadows.
- The packaged build used Xcode 27.3 and the Metal toolchain on macOS 26.7.3.
  See [Mac release notes](release.md) for the exact engine and build environment.

## Acceptance and reuse

Drive cold and warm packaged runs through a crowded wet junction, a tunnel exit and a full-speed bridge crossing, then repeat after 20 minutes.
Require p95 frame time within budget, report p99 and streaming hitches, and reject sustained [memory pressure or growing swap](https://support.apple.com/en-us/guide/activity-monitor/actmntr1004/mac).
Use [stat unit](https://dev.epicgames.com/documentation/en-us/unreal-engine/stat-commands-in-unreal-engine) and `stat streaming` in Development to distinguish CPU, GPU and residency limits before reducing resolution.
If the game thread dominates, reduce distant traffic update rates while preserving player physics frequency.
Tune [r.Streaming.PoolSize](https://dev.epicgames.com/documentation/en-us/unreal-engine/texture-streaming-configuration-in-unreal-engine) from measured demand because it covers only part of unified memory.

Use UE through a separate install and publish only original settings, materials, lighting and captures under the project's terms, respecting [Epic's EULA §§4-5](https://www.unrealengine.com/eula/unreal).
Apple's [MetalFX headers](https://github.com/apple/metal-cpp/tree/8cdde68ae36a636c84cbb48ebcbc8f3b60251ea0/MetalFX) are [Apache-2.0](https://github.com/apple/metal-cpp/blob/8cdde68ae36a636c84cbb48ebcbc8f3b60251ea0/LICENSE.txt) API bindings only, so vendor nothing.
`Host/NSUpscale.cpp` calls the MetalFX framework that is part of macOS.

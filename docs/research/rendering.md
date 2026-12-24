# Night driving on Apple silicon

Start with native arm64, desktop deferred Metal and a fixed night sky on [UE 5.9](https://www.unrealengine.com/news/unreal-engine-5-9-is-now-available).
Build on the M5 Pro and treat the 8 GB M3 as a packaged-game experiment because [Epic's Mac requirements](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine) list 16 GB minimum and 32 GB recommended for development.
Both targets below are unmeasured.

## Starting presets

| Setting | Core (M3, 8 GB) | High (M5 Pro, 48 GB) |
| --- | --- | --- |
| Target | 30 fps, 33.33 ms | 60 fps, 16.67 ms |
| Output and `r.ScreenPercentage` | 1280x720 at 75% (960x540) | 1920x1080 at 75% (1440x810) |
| Upscaling | TAAU, `r.AntiAliasingMethod=2`, `r.TemporalAA.Upsampling=1` | TSR, `r.AntiAliasingMethod=4` |
| `r.DynamicGlobalIlluminationMethod` / `sg.GlobalIlluminationQuality` | 0 / 0, skylight and authored fill | 1 / 2, software Lumen |
| `r.ReflectionMethod` / `sg.ReflectionQuality` / `r.SSR.Quality` | 2 / 1 / 1 | 2 / 1 / 3 |
| `sg.ShadowQuality` / `sg.TextureQuality` | 1 / 1 | 2 / 2 |

Apply [scalability groups](https://dev.epicgames.com/documentation/en-us/unreal-engine/scalability-reference-for-unreal-engine) before individual [console variables](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-console-variables-reference) and check effective values after camera and post-process overrides.
Start both with conventional shadow maps (`r.Shadow.Virtual.Enable=0`), mesh LODs and [World Partition HLODs](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-hierarchical-level-of-detail-in-unreal-engine) that preserve distant bridge silhouettes and lit windows.
Cook Metal SM6 with Generate Mesh Distance Fields for software Lumen and keep hardware ray tracing off.
If memory is tight, compare a dedicated core cook without distance fields against the shared cook before assuming a runtime GI switch saves that memory.

## Night lighting and fallbacks

- Author wetness masks, broken asphalt normals and clear-coat paint so streetlights produce distinct highlights even with reflections disabled.
- Use emissive fixtures at distance, short unshadowed light cones nearby and reserve moving shadows for player headlights.
- On M3, blend [sphere captures](https://dev.epicgames.com/documentation/en-us/unreal-engine/reflections-captures-in-unreal-engine) along streets and box captures in straight tunnels with screen space reflections (SSR).
  Low SSR lacks roughness-aware gloss and loses offscreen traffic, so try `r.SSR.Quality=0` first if GPU-bound and retain captures.
- On M5 Pro, Lumen GI replaces capture lighting even with SSR selected.
  Try Lumen reflections (`r.ReflectionMethod=1`, `sg.ReflectionQuality=2`) only with GPU headroom.
  Check [software tracing limits](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-technical-details-in-unreal-engine) at speed for delayed lighting and missing offscreen skeletal vehicles.
  If over budget, keep SSR and lower `sg.GlobalIlluminationQuality` to 1, then use Core lighting if needed.

## Version checks

- [5.7](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine?application_version=5.7) disables Lumen at Medium, while [5.8](https://dev.epicgames.com/documentation/unreal-engine/lumen-performance-guide-for-unreal-engine?application_version=5.8) and [5.9](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-performance-guide-for-unreal-engine) can use Lumen irradiance fields at Medium on supported platforms.
  Epic's 4 ms High budget is a console target.
- [5.7 added inline tracing on Mac SM6](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-7-release-notes?application_version=5.7) and [5.8 added path tracing](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-8-release-notes?application_version=5.8) with a macOS 26.4+ driver caveat.
  Keep experimental hardware Lumen and MegaLights out of both presets and evaluate beta Nanite with [virtual shadows](https://dev.epicgames.com/documentation/en-us/unreal-engine/virtual-shadow-maps-in-unreal-engine) in a separate build because moving headlights invalidate cached shadows.
- Pin [5.9's recommended Xcode 26.1.1](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-9-release-notes?application_version=5.9) on [Sequoia 15.6 through Tahoe 26.x](https://developer.apple.com/xcode/system-requirements).
  Epic flags Xcode 26.4 as incompatible in its Mac guide.

## Acceptance and reuse

Drive cold and warm packaged runs through a crowded wet junction, a tunnel exit and a full-speed bridge crossing, then repeat after 20 minutes.
Require p95 frame time within budget, report p99 and streaming hitches, and reject sustained [memory pressure or growing swap](https://support.apple.com/en-us/guide/activity-monitor/actmntr1004/mac).
Use [stat unit](https://dev.epicgames.com/documentation/en-us/unreal-engine/stat-commands-in-unreal-engine) and `stat streaming` in Development to distinguish CPU, GPU and residency limits before reducing resolution.
If the game thread dominates, reduce distant traffic update rates while preserving player physics frequency.
Tune [r.Streaming.PoolSize](https://dev.epicgames.com/documentation/en-us/unreal-engine/texture-streaming-configuration-in-unreal-engine) from measured demand because it covers only part of unified memory.

Use UE through a separate install and publish only original settings, materials, lighting and captures under the project's terms, respecting [Epic's EULA §§4-5](https://www.unrealengine.com/eula/unreal).
Apple's [MetalFX headers](https://github.com/apple/metal-cpp/tree/8cdde68ae36a636c84cbb48ebcbc8f3b60251ea0/MetalFX) are [Apache-2.0](https://github.com/apple/metal-cpp/blob/8cdde68ae36a636c84cbb48ebcbc8f3b60251ea0/LICENSE.txt) API bindings only, so defer custom upscaler integration and vendor nothing.

# Packaged Mac performance and replay

Use the [rendering presets](rendering.md) on both physical Macs with native arm64 builds.
These are proposed starting budgets, unverified on hardware.

| Preset | Output | Target | p95 frame interval | Peak game footprint |
| --- | --- | --- | --- | --- |
| Core, 8 GB M3 | 1280x720 | 30 FPS | 33.33 ms | 4 GiB |
| High, 48 GB M5 Pro | 1920x1080 | 60 FPS | 16.67 ms | 12 GiB |

Compare p95 against the unrounded `1000 / target FPS` in milliseconds.
Reject sustained [memory pressure or growing swap](https://support.apple.com/en-us/guide/activity-monitor/actmntr1004/mac) across warm laps even below these provisional limits.

## One drive, three runs

Record only the game's normalized controls by [120 Hz physics tick](handling.md), initial vehicle state, camera, route revision and city and traffic seeds.
Replay through the live controller from a wet junction across the bridge, through a tunnel and back into queued traffic.
Require matching checkpoint order and deck IDs, allowing measured tolerances for time, speed and position because physics can drift.
[UE Replay](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-the-replay-system-in-unreal-engine) reconstructs replicated state and can hide a handling regression.

- **Simulation** - Launch the packaged Development executable with [`-unattended -nullrhi`](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-command-line-arguments-reference) for headless physics, traffic and road contact checks only.
- **Images** - Try `-unattended -RenderOffScreen` with Metal and require a valid frame on the pinned Mac build before relying on it.
  Fall back to a window in a logged-in session if offscreen rendering fails.
  At checkpoints use [FScreenshotRequest](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/FScreenshotRequest) with `bInRestrictToGameViewport=true` and `bInShowUI=false`.
  Require a fresh, decodable image of the expected size and flag blank frames or missing lit landmarks against preset-specific references.
- **Frame pacing** - Run the foreground Shipping build at real speed without screenshots, a debugger or allocation tracing.
  Record build, macOS, refresh rate, frame cap, VSync and power mode.
  Separate first launch from three warm laps and repeat after 20 minutes.
  Report p50, p95, p99, missed budgets and intervals over 50 ms per segment, keeping streaming stalls in the sample.

Use monotonic frame timestamps and check actual display cadence in [Metal System Trace](https://developer.apple.com/documentation/xcode/analyzing-the-performance-of-your-metal-app).
For a diagnostic repeat, set [`MTL_HUD_ENABLED=1` and `MTL_HUD_LOG_ENABLED=1`](https://developer.apple.com/documentation/xcode/monitoring-your-metal-apps-graphics-performance/) on the game process only for per-frame statistics.
Pair [signposts](https://developer.apple.com/documentation/os/recording-performance-data) around each crossing and from each road request to its first successful collision probe, with unique IDs for overlapping requests.
[XCTOSSignpostMetric](https://developer.apple.com/documentation/xctest/xctossignpostmetric) measures elapsed time between matching endpoints and returns no result for an unmatched pair.
Reject incomplete intervals and measure frame pacing separately because a route duration can hide dropped frames.

## Memory attribution

- Sample [`proc_pid_rusage`](https://github.com/apple-oss-distributions/xnu/blob/f6217f891ac0bb64f3d375211650a4c1ff8ca1ea/libsyscall/wrappers/libproc/libproc.h#L111) on the game's own PID once a second and at checkpoints using [`RUSAGE_INFO_V4`](https://github.com/apple-oss-distributions/xnu/blob/f6217f891ac0bb64f3d375211650a4c1ff8ca1ea/bsd/sys/resource.h#L295-L331).
  Compare `ri_phys_footprint` at the same point each lap and record `ri_lifetime_max_phys_footprint` before exit to catch short peaks since launch.
  Mark unavailable readings as missing and keep RSS, virtual size and texture pool figures separate.
  [Apple silicon shares memory](https://developer.apple.com/videos/play/wwdc2022/10106/) between CPU and GPU, so adding Metal allocations to footprint double counts shared costs.
- Compare system-wide `vm_stat` swapout deltas against an idle baseline before attributing growth to the game.
  On a permitted Development PID, compare `footprint -p "$pid" --swapped` and `vmmap -summary "$pid"` at the same junction to locate growing categories.
  For allocation stacks start a separate packaged Development run with [`-trace=default,memory`](https://dev.epicgames.com/documentation/en-us/unreal-engine/memory-insights-in-unreal-engine) and [`-tracefile=<local path>`](https://dev.epicgames.com/documentation/en-us/unreal-engine/trace-in-unreal-engine-5) from launch.

## Failure and privacy rules

Have the launcher require a clean child exit, advancing heartbeat, all checkpoints and an atomically completed result matching a fresh run ID.
Fail on timeout, crash, nonfinite poses, wrong decks or missing road collision on grounded segments.
In Development, reject [Error or Fatal records](https://dev.epicgames.com/documentation/unreal-engine/logging-in-unreal-engine) and [nonfatal ensures](https://dev.epicgames.com/documentation/en-us/unreal-engine/crash-reporting-in-unreal-engine) even on exit code zero.
Parse severity and category so a summary like `0 errors` cannot trigger a failure.
Keep a bounded local history of tick, speed, wheel contacts and cell readiness to explain the first failure.
Keep raw captures, logs and traces in ignored `Saved/` with uploads disabled and omit the optional Crash Report Client.
Never record desktop pixels, global input, microphone audio or other processes' logs.

Write the route driver, checks and summaries in project code using the installed SDK and [Unreal APIs](https://www.unrealengine.com/eula/unreal).
Use [APSL 2.0](https://github.com/apple-oss-distributions/xnu/blob/f6217f891ac0bb64f3d375211650a4c1ff8ca1ea/APPLE_LICENSE) XNU sources as references only and publish only original fixtures and reviewed aggregate measurements.

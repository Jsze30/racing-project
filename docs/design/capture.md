# Capture a Mac drive

Use a packaged Development build for console commands and screenshots.
Measure [Shipping frame pacing](performance.md#packaged-acceptance) on a separate foreground drive without overlays, profiling or screenshots.
Keep captures local under `Saved/` and record the build, Mac model, macOS, preset, resolution, frame cap, VSync and route.

## Sample memory for one process

From the project root, build the sampler once before starting the drive or UE build.

```sh
mkdir -p Saved/Captures
swiftc Tools/Build/footprint.swift -o Saved/Captures/footprint
```

For a running game, copy the PID for The Racing Project from Activity Monitor.
For a compilation, choose the specific build tool or compiler PID you want to measure.
Replace `12345` with that PID and return focus to the game during a drive.

```sh
pid=12345
Saved/Captures/footprint "$pid" 1800 > "Saved/Captures/$pid-$(date -u +%Y%m%dT%H%M%SZ).csv"
```

The second argument sets the maximum duration in whole seconds.
The sampler writes a row immediately and once per second until the limit, process exit or PID reuse.
Use `1` for a single checkpoint sample.
An unreadable PID produces an error on stderr.
The sampler needs no elevated privileges and never follows child processes.

- `utc` gives the sample time in UTC.
  Note the UTC time of each crossing to compare laps.
- `footprint_bytes` and `lifetime_peak_bytes` report the [physical footprint](../research/performance.md#memory-attribution) of that PID alone.
  Read the last peak before quitting to include brief spikes since launch.
  Divide bytes by 1,073,741,824 to compare with the 4 GiB Core and 12 GiB High game budgets.
- `pressure` reports macOS memory pressure across the machine.
  Watch for sustained `warning` or `critical` readings.
- `system_active_wired_compressed_bytes` sums active pages, wired pages and physical pages occupied by the compressor at the host page size.
  This total includes other workloads and excludes inactive pages.
  Keep it separate from the process footprint.
  Blank system fields mean the reading was unavailable.

## Capture FPS and frame times

To show [FPS and thread timing](https://dev.epicgames.com/documentation/en-us/unreal-engine/stat-commands-in-unreal-engine) at launch, pass [`-ExecCmds`](https://dev.epicgames.com/community/learning/tutorials/qEzo/unreal-engine-profiling-with-purpose-performance-lessons-from-a-real-unreal-project) to the Development executable.
Adjust the app path to the package location.

```sh
open "Artifacts/Development/Mac/The Racing Project.app" --args -ExecCmds="stat FPS,stat unit"
```

In a running game, open the Unreal console with the backtick key and enter `stat FPS` and `stat unit` separately.
Repeat each command to hide its overlay.
For a [CSV profile](https://dev.epicgames.com/documentation/en-us/unreal-engine/csv-profiler?application_version=4.27), enter `csvprofile start` at West Quay, close the console and drive across the bridge.
Enter `csvprofile stop` at Breakwater and wait for the file to finish writing before quitting.
For a fixed window, use `csvprofile frames=600` instead of the start and stop commands.
Check the game's writable `Saved/Profiling/CSV/` for a fresh file with per-frame timings.
Use the engine log to locate the output if the package writes outside the checkout.

## Save a native viewport screenshot

On a separate image run, hide the stat overlays and toggle the game HUD off with `showhud` if visible.
At a crossing, press F9 (Fn-F9 on some Macs) or enter [`Shot`](https://dev.epicgames.com/documentation/en-us/unreal-engine/taking-screenshots-in-unreal-engine) in the Unreal console.
Follow the save notification or check the game's `Saved/Screenshots/Mac/` folder.
Open the new image and verify the checkpoint, HUD state and actual viewport dimensions against the [drive checklist](validation.md#review-the-drive-on-screen).
Use only the game viewport and leave desktop recording off.

## Stand at fixed views

Pass `-NightDrive=default "-NightEyes=x,y,z,yaw,pitch,fov;..."` to a Development build for pictures from any point of the map.
Coordinates are world metres, angles are degrees and the field of view is optional.
Each view moves the parked car 24 m ahead of the lens so streaming and lights follow, holds for three seconds and saves its last frame.
Add `-NightSkip=seconds` to let the Skyport's planes and airships run on before the first view, for example to meet a landing.

# Night driving experience

Prototype one signed boulevard, bridge, split ramp and tunnel before expanding the city.
All tuning values and thresholds below are starting proposals.

## Controls and camera

- Bind steering, throttle and brake separately with [UE Enhanced Input](https://dev.epicgames.com/documentation/en-us/unreal-engine/enhanced-input-in-unreal-engine).
  Use independent triggers and an adjustable stick dead zone, softening center response at speed while preserving full countersteer.
  Try 250 ms to full keyboard steer and 120 ms to center, with separate pedal ramps for trail braking.
  Apply smoothing once to avoid compounding [Chaos input rates](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/ChaosVehicles/FVehicleInputRateConfig).
- In cockpit, move the head slightly forward under measured braking and outward under cornering, then damp its return.
  Preserve visible fork dive and let riders reduce horizon roll independently of bike lean.
  Offer a fixed view.
- In chase, look along travel at speed and toward body heading near rest.
  Limit yaw lag during slides so the driver sees the rear tires regain grip.
  Use [spring arm collision](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/GameFramework/USpringArmComponent?application_version=5.5) to retract at walls and ease back out.
  Check the selected engine build for [spring arm judder documented through UE 5.4](https://issues.unrealengine.com/issue/UE-216449).

## Finding the exit

Run A* on traffic's directed lane graph, keeping legal connections across unloaded districts.
Minimize travel time with a penalty for late lane changes.
Match elevation, heading and previous lane to distinguish stacked roads and reroute forward after a missed exit.

Use dashboard instruments in cockpit and show only speed and gear in chase.
When navigating, add one arrow, distance and the district name printed on overhead signs.
Offer scalable text plus contrast controls and HUD toggles like those in [Forza Horizon 5](https://support.forza.net/hc/en-us/articles/4409280058259-Forza-Horizon-5-Accessibility-Support).
Weight [exposure metering](https://dev.epicgames.com/documentation/unreal-engine/auto-exposure-in-unreal-engine?lang=en-US) toward the road to reduce brightness swings from passing neon.

## Proposed drives and acceptance criteria

Record build, vehicle, starting pose, weather, traffic seed, resolution and graphics settings.
Replay timestamped device inputs at a fixed physics step for three runs per view, then drive manually to judge recovery and navigation.

- **Steer and brake** on dry pavement at 80 km/h by holding full left then right for 150 ms each, releasing and braking fully.
  For each device compare input-to-steer delay, peak yaw rate and axle loads at 30 and 60 FPS.
  Flag stopping distances differing by over 5% between caps.
- **Cross a bridge joint** on a banked bend at 60 km/h by car and bike, dropping from 60 to 30 FPS at impact.
  Compare with steady playback at matched positions and reject horizon jumps, clipping or continued bounce after suspension settles.
- **Approach a stacked exit** at 100 km/h in light traffic, taking it once and missing it once.
  Require six seconds of warning (167 m), no false deck changes and one legal reroute after the miss.
- **Follow a braking car** at 50 km/h from wet neon streets through a tunnel.
  Check footage and matched frames on both tiers for legible signs, distinct brake lights, continuous lane edges, no exposure flashes and no [temporal ghosting](https://dev.epicgames.com/documentation/unreal-engine/temporal-super-resolution-in-unreal-engine).

Report cold and warm p50, p95 and p99 frame times, frames over budget and peak memory pressure alongside [Unreal Insights](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-the-timing-panel-in-unreal-insights-for-unreal-engine) traces.
Targets remain unverified at 30 FPS (33.3 ms) on 8 GB M3 and 60 FPS (16.7 ms) on 48 GB M5 Pro.

## Reuse boundary

Study VDrift's [input shaping](https://github.com/VDrift/vdrift/blob/b4338c00ae8449385709e928deb873384cfef75f/src/carcontrolmap.cpp#L32-L71) and [damped mount](https://github.com/VDrift/vdrift/blob/b4338c00ae8449385709e928deb873384cfef75f/src/camera_mount.cpp#L1-L85) as GPL-3.0-or-later references only.
Borrow the ideas behind CARLA's [lane graph](https://github.com/carla-simulator/carla/blob/0.9.15/PythonAPI/carla/agents/navigation/global_route_planner.py#L223-L302) and [ScenarioRunner route definitions](https://github.com/carla-simulator/scenario_runner/blob/94ff3b8af752bad2b9d464ad5105868906aa34c0/srunner/tools/route_parser.py#L55-L94).
[CARLA distinguishes MIT code from CC BY assets](https://github.com/carla-simulator/carla/blob/0.9.15/README.md#L132-L145) and [ScenarioRunner uses MIT](https://github.com/carla-simulator/scenario_runner/blob/94ff3b8af752bad2b9d464ad5105868906aa34c0/LICENSE).
Write original logic, tuning, routes, instruments and signage without importing source, sample data or commercial artwork.

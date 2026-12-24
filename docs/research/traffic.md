# Light traffic for a streaming city

Build original C++ traffic processors on [Mass Gameplay](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-mass-gameplay-in-unreal-engine) using the [city road graph](streaming.md) shared by pavement, markings and navigation.
Use its directed links and cumulative distances directly, adding [ZoneGraph](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/ZoneGraph/UZoneGraphSubsystem) only if another system needs Unreal lane queries.
Keep [Epic's engine plugins](https://www.unrealengine.com/eula/unreal) in the engine installation and publish only original project code, road data and assets.

## What to borrow

| Reference | Useful idea | Why keep it outside the game |
| --- | --- | --- |
| [SUMO](https://github.com/eclipse-sumo/sumo/blob/a99355615cc616e2db2b1d5746681066d888ba85/NOTICE.md#declared-project-licenses) (EPL-2.0, conditional GPL-2.0-or-later) | Offline queue and discharge comparisons using [Krauss safe speeds](https://sumo.dlr.de/docs/Car-Following-Models/index.html) | [TraCI](https://sumo.dlr.de/docs/TraCI/index.html) adds TCP synchronization and even in-process libsumo needs a second road model. |
| [CityFlow](https://github.com/cityflow-project/CityFlow/blob/81ee0f47659ca66177a71f81676691c58ee89184/LICENSE.txt) (Apache-2.0) | Explicit [lane-to-lane paths](https://github.com/cityflow-project/CityFlow/blob/81ee0f47659ca66177a71f81676691c58ee89184/docs/source/roadnet.rst) grouped into signal movements | Its planar network needs extra logic for stacked interchanges and streamed geometry. |
| [CARLA](https://github.com/carla-simulator/carla/blob/8bc8bde3b344d993d2bf5d811716fb9ee3fbd057/README.md#carla-licenses) (MIT code, CC BY assets) | [Full physics](https://github.com/carla-simulator/carla/blob/8bc8bde3b344d993d2bf5d811716fb9ee3fbd057/Docs/core_traffic_manager.md#hybrid-physics-mode) only near the player | Distant vehicles teleport between updates and its docs flag [incorrect junction priorities](https://github.com/carla-simulator/carla/blob/8bc8bde3b344d993d2bf5d811716fb9ee3fbd057/Docs/core_traffic_manager.md#vehicle-behavior-considerations). |

## Following and merging

- Store lane ID, distance along lane, speed and intended exit per car.
  Maintain ordered lane occupants so each car checks its leader across the next connector without scanning the fleet.
  Sample the banked lane pose by distance and brake ahead of bends using a speed cap of `sqrt(lateral acceleration limit × radius)`.
- Implement the [Intelligent Driver Model](https://traffic-simulation.de/info/info_IDM.html) for smooth acceleration from speed, bumper gap and closing speed.
  Start with 1.5 s headway, 2 m stopped gap and 2 m/s² comfortable braking.
  Treat a denied stop line as a stationary leader and limit travel to the available gap each step.
- Choose turn lanes early and apply [MOBIL](https://traffic-simulation.de/info/info_MOBIL.html) only when a merge or pass is useful and the new follower can brake comfortably.
  Occupy both lanes during the maneuver and take the next exit if the gap never opens.

## Junctions and signals

- Precompute conflicts between straight and turning paths from swept vehicle widths on the same deck.
  Reserve the conflict areas and a [vehicle-length gap downstream](https://sumo.dlr.de/docs/Simulation/Intersections.html#junction_blocking) together before entry.
  Treat the player's predicted path as occupied even when they run a red.
  Yield to through traffic on priority roads, break all-way stop ties by arrival then stable ID, and alternate queued zipper merges.
  Hold reservations until the rear clears, including after a crash.
- Drive lamps and permissions from one [signal clock](https://sumo.dlr.de/docs/Simulation/Traffic_Lights.html#coordination) using `phaseTime = positiveModulo(simulationTime - junctionOffset, cycleLength)`.
  On a 60 s cycle, start each successive arterial green 20 s later for blocks 300 m apart at 15 m/s.
  Use protected turns, amber for cars already too close to stop, then all-red clearance.

## Streaming and CPU budget

- Reuse the road streamer's lookahead and spawn only on decks with confirmed collision.
  Retain queue counts, signal offsets and stable lane IDs across unloads.
  Recreate traffic only in unseen gaps, including checks against mirrors.
- Start with 20 Hz decisions near the player and junctions, 5 Hz for distant cruising and counts alone beyond sight.
  Interpolate instanced cars every frame and promote predicted contacts to pooled physics actors before impact, preserving pose and velocity.
  Keep collision checks at physics rate and delay demotion until vehicles separate.
- Profile a tunnel exit into queued bridge traffic on both Macs.
  Start with a 5% frame budget for traffic CPU at the 95th percentile, about 1.67 ms on the 8 GB M3 at 30 FPS and 0.83 ms on the 48 GB M5 Pro at 60 FPS.
  These are unmeasured targets, so trim distant traffic for CPU pressure and shrink the physics radius for solver pressure while protecting imminent contacts.

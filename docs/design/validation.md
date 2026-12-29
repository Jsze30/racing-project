# Validate a drive in The Racing Project

Use the same [Port Sable roads and nine vehicles](README.md) for simulation, footage and hands-on review.
Treat these limits as provisional until measured.
The [24 packaged turn checks](playback.md#repeat-the-handling-checks-in-unreal) cover the original six vehicles only.
Keep earlier measurements with their build and report the three hypercars separately.

## Record a drive

Drive each maneuver in the game and keep one clean recording per vehicle and input device.
Save exact hardware, OS, renderer settings, build, graph and tuning revisions, city and traffic seeds, initial clock tick, vehicle state, camera and control settings.
Start from a fresh world and include the approach so the suspension, traffic and signals reach the maneuver naturally.
Record normalized [driving inputs](../research/inputs.md) before steering and pedal ramps, keyed by the 120 Hz simulation tick.
Replay through the same controller without correcting the pose, advancing the clock during pause or skipping ticks on slow frames.
Define each checkpoint by directed lane, deck and distance along the lane.
Detect crossings between consecutive poses so a fast bike cannot skip a checkpoint.
Compare the crossing tick, lateral offset and speed with the approved drive within 6 ticks, 0.5 m and 1 km/h respectively.
Apply those limits to short maneuvers from a common start, since small steering differences accumulate over a city lap.
On long drives require the ordered crossings, correct decks and a finish within 5% of the recorded time.
Stop at the first unexpected deviation and retain the prior 10 seconds of demands, wheel contacts, pose, traffic and cell readiness.

## Drive the wet roads

Repeat each short drive three times at 30 and 60 FPS with traffic off unless the maneuver needs it.
Run the [handling](../research/handling.md) checks in all seven cars, then repeat the braking and seam checks on both bikes.

- Enter a wet Kiln straight at 80 km/h beside a lane stripe.
  Demand full left for 18 ticks, full right for 18 ticks, then release and brake fully.
  Compare steering onset, peak yaw rate, axle loads and distance from brake demand to speed below 0.5 km/h for 60 consecutive ticks.
  Require the median stopping distances at the two frame caps to agree within 5% for each vehicle and device.
  Watch for body roll through neutral, front compression under braking and gradual recovery as the driver eases off in a second pass.
- Descend Highbank at 60 km/h and brake at a fixed roadside marker before a bend.
  Release part of the brake to turn in, then accelerate out without crossing the centerline.
  With the controller brake held, require less than 0.1 m of drift over five seconds at a stop on the grade.
  On keyboard, holding S through a stop should engage reverse and holding W should bring the vehicle back to drive.
- Cross the high bridge joint at 60 km/h in a steady turn, then repeat with a drop from 60 to 30 FPS at contact.
  Reject a missing road hit, an abrupt horizon jump, a camera crossing the barrier or continued camera bounce after the body settles.
- Ride the Kite 900 and Wraith through a Helix curve, slow to walking speed, turn tightly and stop.
  On a level bend of 60 m radius with enough grip, compare steady [bike lean](../research/bikes.md) at 20 m/s with the [34° target](dynamics.md).
  Flag errors above 5 degrees for review and require both bikes to settle within 2 degrees of upright within two seconds at rest.
  Check that the rider follows the lean with hands on the bars and boots on the pegs, then straightens without repeated steering corrections.

## Cross the city

Measure connected [road length](../research/city.md) along built 3D centerlines reachable from West Quay with a legal return path.
Count each physical road once across directions and lanes, including distinct ramps, and require at least 60 km.
Drive a continuous Kestrel R lap from West Quay over the high bridge to Breakwater and across the lower span into a queued Kiln junction.
Continue through Helix and Northline, take the mountain tunnel west, then return through Crown and Lantern to the ferry pullout.
Repeat in the Kite 900 over Highbank, then use the secondary crossing in both directions to check the alternatives.

- Approach the Breakwater exit at 100 km/h and read its destination at least 167 m before the last legal lane change.
  Check the [12 px lettering](signage.md) stays fully visible for 0.6 seconds in chase, cockpit and leaning bike views.
  With guidance on, take the exit once and miss it once, requiring one legal reroute after the miss and no false deck change.
  Reverse direction at the first legal opportunity and check for missing pavement, duplicate props and [late scenery](../research/streaming.md).
- Follow a car at 50 km/h through the tunnel toward a red signal with a seeded queue.
  Compare the visible lamps with [movement permissions](../research/traffic.md) until the queue clears.
  Reject conflicting greens, overlapping cars, new entries on red or a stationary queue after a full unobstructed green.
- Open [vehicle selection](driving.md) in a clear pullout in sight of moving traffic and cycle through all nine vehicles.
  Verify that the clock, signals and traffic stay frozen and each selection resumes on the same deck with valid wheel support.
  Repeat with a held throttle during focus loss and pad disconnect, then check for neutral controls on explicit resume.

## Review the drive on screen

Run the shared C++ simulation first, then replay in packaged Development with `-nullrhi` to check cooked data and controller behavior.
Fail a run on nonfinite state, missing grounded collision, an Unreal error or ensure, a stalled clock outside pause or an incomplete result.
Require a fresh run ID, all expected checkpoints and a clean exit before accepting the result.
Capture [Metal footage](../research/performance.md) separately in chase and cockpit on both presets, switching to a visible game window if offscreen capture fails.
Save a HUD-free frame at each crossing and a game-only clip with the HUD from five seconds before to five seconds after each maneuver.
Reject stale, blank or wrong-size images and clips with missing timestamps or gaps over two expected frame intervals.
Review each clip at driving speed before stepping through defects at matching simulation ticks.

- Identify the Kiln cranes from the low span and distinguish both prongs of Crown on the westbound high bridge.
- In Lantern, check that [wet reflections](../research/streets.md) break over patched tar and leave lane edges, gutters and covers visible.
- At each portal, keep the lead car's brake lamps distinct from running lights and the road visible above its roof.
  Reject exposure flashes, trailing lamp images, vanishing signs and visible jumps in the skyline.
- Compare rear views of [all nine vehicles](README.md#garage) during launch, braking and cornering for wheel clipping, sliding tires and mismatched lamp states.
  Check speed and gear at both output sizes and in a narrow window for clipping or overlap.

## Verify the Mac package

Follow the [release plan](../research/release.md) to cook the startup map, graph and runtime assets from a clean checkout on the M5 Pro.
The [Mac build](../../README.md#build-for-mac) signs the app locally for the build Mac.
Clean-machine checks remain pending until a distributable build exists.
Time launch to the first responsive steering input at West Quay and record the cold lap separately.
Visit every district, select each vehicle, change a setting, quit and verify the saved choice on relaunch.
Reject missing materials, roads, vehicles or dependencies on editor files.

Measure foreground Shipping laps without recording, tracing or a debugger on the [two physical targets](../research/rendering.md).
Run three warm Kestrel R laps and repeat after 20 minutes of driving.
Run the [streaming stress segment](performance.md#packaged-acceptance) separately to isolate faults during rapid reversals and relocations.
Report p50, p95 and p99 presented frame intervals by segment, missed budgets and every interval above 50 ms, including streaming stalls.
Limit warm segment p95 to 33.33 ms on Core (1280×720, 8 GB M3) and 16.67 ms on High (1920×1080, 48 GB M5 Pro).
Sample process footprint each second and at crossings, with lifetime peaks limited to 4 GiB on Core and 12 GiB on High.
Reject sustained memory pressure or swap growth above idle across laps.

## Feed findings back into tuning

Ask a new driver to reach a landmark seen from the bridge without a map or coaching, then find another way back.
Drive the reversal and descent manually on keyboard and pad to judge whether grip loss feels predictable and recoverable.
Record the first confusing turn, unwanted steering correction or lost sightline by checkpoint and tick, then ask what cue they expected.
Keep the failing inputs, logs and game footage locally under `Saved/` with the build and run ID.
Change one cause at a time and compare the same maneuver, neighboring segment and full lap against the previous build.
Replace a reference only after reviewing the paired clips and recording why the change improves the drive.

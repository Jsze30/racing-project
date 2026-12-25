# Streaming and frame budgets

## One graph, two hosts

Load the [city](README.md) once into the shared C++20 library and freeze its road spans, junctions, lane links, deck IDs and district boundaries for the session.
Derive the collision index, traffic paths and mesh inputs from that snapshot, with all distances in meters and conversion to centimeters confined to Unreal.
Keep every road surface, barrier hull and deck lookup resident for 120 Hz wheel and body queries regardless of visibility.
Before allowing motion, prepare a lightweight visual for every road, junction, portal, bridge rail, critical sign and signal plus the district silhouettes.
Keep these resources resident but cull their draws by bounds and substitute detailed sections individually.
Drive even the cheapest signal heads from the same live phase as traffic.

Use [128 m square cells](../research/streaming.md) to limit the amount replaced at one crossing.
Compute signed coordinates with `floor(x / 128)` and `floor(y / 128)`, including west and north of the origin.
Split road strips at centerline crossings of grid boundaries and assign each interval to the cell containing its midpoint.
Assign junctions and buildings once by anchor, indexing every touched cell by the full feature bounds so an overhang can request its owner.
Keep overlapping decks distinct and follow only explicit graph connections at intersections.
Compute each boundary ring once from the source curve, including position, tangent, bank, width and cumulative distance for [paint and pavement UVs](../research/streets.md).
Keep those vertices and attributes fixed across detail levels and simplify only interior samples.

Key chunks by graph revision, generator version, city seed, signed cell coordinates, layer and detail level.
Visit features in stable ID order and derive each random choice from the seed, generator version, feature ID and a fixed attribute tag.
Exclude worker order, requested detail and cell residency from window occupancy and parcel choices.
Emit a double precision cell origin, local float positions, normals, signed tangents, UVs, colors, 32-bit indices, material ranges and instance transforms with stable kit IDs.
Keep Unreal handles outside these arrays and supply the same builder with a synchronous executor for headless inspection.
Compare sorted chunk manifests across hosts using counts, bounds and checksums of explicitly ordered little-endian fields with positions rounded to millimeters.
Report the first unequal key and boundary sample before inspecting rendered frames.

## Detail and travel

Measure horizontal distance to the closest point of each chunk's bounds from either the driver or camera.
Select the nearest matching band and keep its detail until 32 m past the outer edge to avoid repeated swaps.

| Band | Core radius | High radius | Visible content |
| --- | ---: | ---: | --- |
| Near | 128 m | 192 m | Drain covers, recessed shops, curb joints, lamp fixtures and road repairs |
| Street | 384 m | 640 m | Continuous curbs, grouped facades, filtered windows and sign faces |
| District | 896 m | 1,536 m | Block masses, roof profiles, crane booms and portal surrounds |
| Beyond | City extent | City extent | Resident roads and landmark silhouettes |

Preserve the Crown fork, Highbank beacon and bridge pylons across swaps with no blank frame, doubled surface or change of window pattern.
Keep the player at full detail and budget traffic separately using [proximity and predicted contact](../research/traffic.md).
Recompute requests every 100 ms and immediately on a cell change, travel reversal or relocation.
Use actual planar velocity projected onto the current span to select the leading direction, including backward travel and skids.
Prefetch street detail along every reachable exit for at least `v × (L + 0.1) + v² / (2a) + 128` meters beyond the driver.
Use the greater of current speed and vehicle design top speed for `v` in m/s and the smallest positive measured wet downhill braking magnitude for `a` in m/s².
Start `L` at 1 s and replace it with the preset's measured p99 seconds from request to visible replacement.
Traverse by shortest path distance with a visited cost per directed span to bound loops, prioritizing earliest arrival within the queue budget.
Always request a 256 m street radius in every direction and retain the trailing 256 m of traveled spans for two seconds after a reversal.
On reversal, reprioritize the previous approach immediately and keep drawing the best available resident surface during promotion.

For a teleport, invalidate outstanding requests with a new generation and retain the current pose until the target is safe.
Check target bounds, occupancy, expected deck and wheel support against resident geometry and confirm the destination road visual is ready.
Reject invalid targets without moving the vehicle and coalesce repeated requests to the latest destination.
At a simulation tick boundary, apply the destination pose and requested velocity, reset suspension history, set both interpolation samples equal and signal a camera cut.
Rebuild priorities from the destination without traversing intervening cells or waiting for optional scenery.

## Bounded mesh work

Let the scene component submit immutable chunk requests to UE tasks and resolve [cooked kits](../research/authoring.md) asynchronously by ID.
Prioritize occupied and incoming road sections, then nearby blocks, then distant decoration, breaking ties by chunk key.
Cap concurrent builds at 2 on Core and 4 on High and reserve scratch and output bytes before dispatch.
Limit combined worker scratch, pending uploads and staging copies to 64 MiB on Core and 192 MiB on High.
Split oversized batches at feature or strip boundaries and stop admitting speculative work when reservations run out.
Cancel between features and discard stale generations or superseded detail requests both on completion and before publication.
Release each reservation on cancellation, failure or transfer to resident storage and never wait for workers on the driving thread.
Only the game thread may create components, bind materials or submit mesh buffers, with visual collision disabled.
Batch repeated geometry by cell, kit and material, using instance data for brightness.
Stage sections of at most 512 KiB and stop scheduling uploads after 2 MiB or 1 ms per Core frame and 4 MiB or 0.75 ms per High frame, whichever comes first.
Switch coverage in one render update once all replacement sections are ready, then recycle old buffers after render completion.
Charge retiring allocations until released and drop the last kit reference when no active, pending or retiring chunk needs it.
Under memory pressure, discard speculative results, evict distant decoration and reduce facade detail before touching nearby street cues.
If a build or asset load fails, retain the resident substitute and log the failing key once per revision.

## Packaged acceptance

Treat these [Metal presets](../research/rendering.md) and limits as unverified targets for native arm64 Shipping builds.

| Metric | Core, 8 GB M3 | High, 48 GB M5 Pro |
| --- | ---: | ---: |
| Internal to output | 960×540 to 1280×720 | 2048×1152 to native, at most 3840×2160 |
| Frame rate and p95 interval | 30 FPS, 33.33 ms | 60 FPS, 16.67 ms |
| p95 game thread including traffic and uploads | 12 ms | 7 ms |
| p95 traffic CPU within game thread | 1.67 ms | 0.83 ms |
| p95 render thread / GPU | 12 / 29 ms | 7 / 14 ms |
| Peak process footprint | 4 GiB | 12 GiB |

Measure overlapping thread and GPU timings separately and judge pacing by presented frames.
Replay [tick-indexed controls](../research/performance.md) from West Quay across both spans, through a queued Kiln junction and out of the northern tunnel.
Include a high-speed turnaround, immediate reverse across a cell seam and repeated relocations between stacked roads in a separate stress segment.
Require zero missing grounded contacts, wrong decks, road gaps or stale replacements and record fallback duration, queue peaks and request-to-visible p99.
In diagnostic runs, trace enqueue, worker start, completion, upload and first visible frame under a unique request ID, reporting cancellations separately.
Record exact hardware, OS, build, renderer settings, power mode, refresh, sync, cap, seeds and route revision.
Separate cold launch, three warm laps and a repeat after 20 minutes, reporting p50, p95, p99, missed budgets and intervals over 50 ms by segment.
Sample process physical footprint each second and at checkpoints, capture lifetime peak before exit and reject sustained memory pressure or rising swap above idle.
Track Metal allocations separately to avoid counting shared memory twice.
Use separate Development traces for stalls and separate image captures for seam inspection, keeping the pacing run free of both.
For CPU overruns, defer decorative uploads and reduce distant traffic decision frequency while retaining 120 Hz contact checks.
If GPU time exceeds budget, reduce reflections and secondary lighting first, preserving road markings, brake lamps and signal contrast.
Only foreground runs on both target Macs can establish whether the packaged game meets these budgets.

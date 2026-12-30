# Traffic and recovery

Keep traffic in the [shared C++ simulation](README.md) so the Unreal pawn and scenario playback encounter the same drivers.
Use a bounded array of cars and ordered occupants per directed lane for the [traffic model](../research/traffic.md).
Unreal interpolates poses and displays lamps without running another lane graph, vehicle solver or signal clock.

## Pavement and movements

Use the [street surface](streets.md) cut rows, curb returns and fitted junction plane for every same-deck movement.
Measure front bumper distance to the upstream edge of the generated [stop bar](streets.md#stop-boxes-and-paint), keeping the full 6 m stop box in the approach lane.
Join legal inbound and outbound lane centers with tangent-matched cubic curves projected onto that surface.
Connect right turns to the rightmost outgoing lane, preserve lane order through the junction and route protected lefts from median pockets.
Sample by 3D arc length at most 0.5 m apart, subdividing until chord error falls below 1 cm.
Use these samples for vehicle poses, curvature, [dotted guide lines](../research/streets.md) and distance to the next stop bar.
Sweep the longest and widest fleet dimensions together along each movement with 0.30 m side clearance.
Reject curb strikes and record the entry and exit distances of overlapping sweeps as conflict areas for each movement pair.
At [stacked crossings](../research/city.md) allow deck changes only along authored links, including the ramp connections at the ends of the Northline tunnel.

## Finding the road

Index every span by its full 3D bounds in the [resident road data](../research/streaming.md), independent of visible cells.
Use the first reachable driveable face from each [suspension sweep](dynamics.md#contact-pitch-and-roll) within its travel and normal limits.
Use the load-bearing contacts to select the deck, keeping the previous support on ties at welded seams.
Within that surface rank lane projections by lateral distance, then continuity with the previous lane and heading alignment.
For a reversing or spinning car use footprint overlap to mark every occupied lane regardless of its direction.
While airborne retain the last lane for route context only, applying no tire forces or height correction until actual contact resumes.
A fall from the high bridge can land on a lower road only through a physical sweep against that road.

## Driver decisions

Store stable ID, lane, distance, speed and chosen exits per car, seeding legal route choices by traffic seed, car ID and junction visit count.
Choose the next movement at least 8 s or 100 m ahead, whichever is farther, and prefer through routes over immediate returns.
Walk the planned connectors for leaders and bends through at least the stopping distance plus 2 s of travel.
Limit desired speed to the lesser of the lane limit and the upcoming bend speed `sqrt(2.5 × radius)` in SI units, propagating limits backward with 2 m/s² braking.
For speed v, leader speed u and bumper gap s, use desired gap `d = 2 + max(0, 1.5v + v(v-u)/(2 sqrt(1.5 × 2)))` in meters.
Command `1.5 × (1 - (v / desiredSpeed)^4 - (d / max(s, 0.1))²)` m/s², omitting the gap term on an open lane.
Treat denied entries as stationary leaders at the bar and brake directly for a zero target speed.
Clamp normal acceleration to [-4, 1.5] m/s², prevent negative speed and limit forward travel to remaining free space every physics tick.
Signal 1 s before a necessary lane change and blend lateral offset over 3 s with zero endpoint velocity and acceleration.
Require 2 m plus 1.5 s of headway front and rear at completion and reject changes requiring the new follower to brake harder than 2 m/s².
Reserve both lanes during the change, abort before departure if blocked and take a legal alternate exit if the pocket is missed.
Keep tail lamps dim, brighten both brake lamps under braking and while held, and flash the selected indicator at 1.5 Hz through the turn.

## Signals and priority

Compute `positiveModulo(tick - offsetTicks, 7200)` at 120 Hz and publish the movement permissions and lamp states together.
Freeze the tick, reservations, indicator timers and vehicle motion during vehicle selection.
For successive quay junctions offset green by the intervening travel time at 15 m/s, or 2,400 ticks per 300 m.
Use the following half-open intervals in seconds with all unlisted movements red.

| Movement | Green | Amber | All red |
| --- | --- | --- | --- |
| Arterial through and right | 0-20 | 20-23 | 23-24 |
| Arterial protected left | 24-30 | 30-33 | 33-34 |
| Cross street through and right | 34-46 | 46-49 | 49-50 |
| Cross street protected left | 50-56 | 56-59 | 59-60 |

Mount hooded 0.3 m lenses above the far side of each approach with separate left arrows and a near-side repeater visible from the stop bar.
At 60 m with bloom disabled, each approaching driver should see one distinct active color per head against a dark backplate.
At amber onset allow only cars closer than `0.25v + v²/(2 × 3)` meters to continue if clear, and forbid new entries on red.
Before crossing, atomically reserve all conflicting areas and an outgoing gap of car length plus 2 m, including claims from other entries.
Release each area after the rear clears it, retaining physical obstructions across phase changes and replacing crashed cars' future claims with their actual footprints.
Project the player's swept footprint 2 s ahead using velocity and yaw rate even against a red light, withholding conflicting grants without constraining player inputs.
Alternate queued approaches at zipper merges, yield from side streets to priority roads and resolve all-way stops by first stopped tick then stable ID.
In a race, hold a car at the junction while a racer comes at it in the lane it wants, or is stuck in the narrow street beyond.
In a Chase against the computer, let a car in the outer lane blink, move over to the curb by up to 1.2 m and ease off by a quarter when one of the two comes within 4 s, but not close to a junction, and hold it still while somebody passes beside it.
Discard unentered claims when the car stops short for another hazard or its permission expires, then arbitrate again next tick.

## Contact and recovery

At 120 Hz gather pairs using swept 3D bounds expanded for rotation, including barriers, walls, deck undersides and vehicles across lane boundaries.
Sweep convex hulls using relative motion and angular speed bounds, advance to earliest contact and resolve closing velocity and friction at the contact point.
Brake a car that leans on a barrier at speed as hard as its pedal would, so a rail is never the quick way around a bend, but keep a short touch or a push by another car free of it.
Transfer struck traffic from lane motion to the [shared rigid body solver](dynamics.md) before applying the impulse, preserving pose, linear velocity and angular velocity.
Initialize wheel speed from rolling speed and spring compression from ride height so activation adds no [suspension kick](../research/handling.md).
Repeat through the remaining tick, resolving simultaneous hits in stable ID order and holding affected bodies at their last safe poses if eight advances fail to clear contact.
Use shallow separation correction for initial overlap and suppress internal triangle edges at pavement seams.
Return a car to lane control after 1 s grounded within 0.3 m and 8° of a clear lane, blending steering from its current pose.
Keep a disabled car solid until it can retire unseen and route approaching cars around it where legal.
On manual reset, submersion or 3 s immobilized upside down, search [recorded poses](driving.md#choosing-and-recovering-a-vehicle) newest first on the last supported deck.
Reject stop queues, require every tire supported and sweep 3 s of predicted traffic against the selected vehicle and rider with 0.5 m clearance.
Reserve the gap before committing a reset or vehicle change, falling back to connected pullouts and finally the traffic-free West Quay start.
Reset velocities, wheel spin, suspension to static sag and [bike balance](../research/bikes.md) to upright, then release old occupancy and seed both interpolation snapshots together.
Include traffic hulls and overhead decks in the [chase sweep](driving.md#views) even when the car and lens occupy different cells.
During a [bridge impact](../research/experience.md), retract immediately and recheck the damped lens segment on extension so it cannot pass through a rail during a spin.

## Population and cost

Allow up to 160 cars around one person at Moderate, 256 at Busy and 512 in a room.
Use original unbadged compact and estate bodies with shared paint variants and a roof lamp variant for taxis.
Start the compact at 4.1 × 1.8 × 1.5 m and 1,300 kg and the estate at 4.8 × 1.9 × 1.55 m and 1,700 kg.
At Light, target 4 cars on Highbank, 5 on expressways and 7 in town.
In races and in a Chase, target 12, 18 and 24 at Moderate and 28, 48 and 60 at Busy.
Change the target at the boundary without blending and let queues drain naturally.
In free driving, fill the streets from Moderate up by cars per kilometre of lane: 9 on expressways, 9 on avenues, 5 on ramps, 6 on the ridge and 5 on local streets.
At Busy take 21, 18, 9, 11 and 10, which is [level of service](https://www.txdot.gov/manuals/des/tsp/chapter-9-segment-analysis--freeways--multi-lane-h/9-3-hcm-based--mesoscopic--analysis/9-3-4-measures-of-effectiveness--moes-/9-3-4-2-freeways.html) D to E on an expressway, and vary each lane by up to 30 percent.
Keep that density within 260 m of the player and, ahead of them, as far as 660 m where the street lies in open view.
There, start a new car from 160 m on where a house, a hill or a deck hides it, or beyond 540 m, and at most six in one decision.
Where a slip road joins one of those expressways without a light, let both sides drive as if in one lane from its bar on.
There, let a car go when the one behind it hardly has to brake, accept a shorter gap after 16 s, and at walking pace let the others give way to it.
Give those drivers speeds from 78 to 116 percent of the limit, with the inner lane the faster one, and start no two side by side, so that gaps keep opening.
Let three cars at a time head down a narrow two-way street, and one more per 400 m, because its junction clears one only every few seconds.
On the course of a race, let cars turn into such a street only the way the race goes, because nobody gets past where two meet.
In a Chase, which can go anywhere, let no car turn in.
Keep cars off a one-lane ramp of the course too, because a racer behind a queue there has no way past.
Where barricades close a course, let nobody turn into a street that only leads to one of them, and take out the cars already in such a street on the cut to the grid.
Where the course has more lanes, start no car going the race's way within 45 m of one in the lane beside it, so that racers can weave through.
When a racer resets, take out the cars slower than 5 m/s on the course within 60 m unless somebody else in the room sees them or is within 18 m of them.
Prioritize reachable approaches and queues, spawning at most one car per 0.5 s in unseen gaps 180-450 m along the road with confirmed support and safe following distance.
Reject candidates within 100 m straight-line distance, inside junctions or within 4 s of a predicted player encounter, including wrong-way approaches.
Match the leader's speed up to the local speed cap and apply the lane-change gap checks before insertion.
Populate before the first visible frame, then exclude the active view and mirrors from creation and retirement, preserving distant queue counts beyond 550 m.
If all slots are occupied, defer arrivals until space frees up without removing visible cars or active reservations.
Replan every 6 ticks within 120 m, approaching a junction or near a predicted contact, and every 24 ticks elsewhere, staggering work by stable ID.
Recheck entry permission, collisions and braking gaps each tick even when a driver skips replanning.
Target [p95 traffic CPU time](../research/performance.md) below 1.67 ms per M3 frame and 0.83 ms per M5 Pro frame at the tunnel exit into a queue.
If over budget, reduce distant route planning frequency first and preserve nearby decisions, physical contacts and signal timing.

# Driving Port Sable

Start in the Kestrel R at rest in the West Quay garage threshold, facing the high bridge in chase view.
Hold the brakes until throttle input and leave guidance off.

## Controls

Map [Enhanced Input](../research/inputs.md) to timestamped demands and consume each change at the first 120 Hz tick at or after its timestamp.
Use button positions for unfamiliar pads and show the current bindings in Pause.

| Action | Keyboard and mouse | Gamepad |
|---|---|---|
| Steer | A / D or left / right | Left stick X |
| Throttle / service brake | W / S or up / down | Right / left trigger |
| Handbrake or bike rear brake | Space | Bottom face |
| Toggle drive and reverse | R | Left face |
| Cycle chase, cockpit, nose | C | Top face |
| Look around | Mouse movement | Right stick |
| Look back while held | Q | Right shoulder |
| Choose vehicle | G or 1 through 6 | D-pad up |
| Choose route | M | D-pad right |
| Photo mode | P | D-pad down |
| Reset after holding 1 s | Backspace | D-pad left |
| Pause | Escape | Menu / Options |

Combine aliases with OR per direction, subtract left from right and cancel opposing keys.
Slew keyboard steering from center to lock in 250 ms and back in 120 ms, returning through center before applying opposite lock.
Ramp keyboard throttle and brake independently to full in 150 and 75 ms respectively and release each in 100 ms.
Rescale adjustable dead zones to full travel once, starting at 8% axial for steering, 2% per trigger and 12% radial for look.
Pass triggers independently and shape signed stick input x as `(1-k)x + kx³`, increasing k linearly from 0 to 0.4 over 0 to 30 m/s.
Bypass keyboard ramps for analog input and leave road wheel limits and [bike balance](../research/bikes.md) to handling.
Use automatic shifts and accept direction changes only below 0.3 m/s with brake held and throttle released.
Use the [drivetrain reverse limits](dynamics.md) and keep steering relative to the vehicle in both directions.

## Views

Advance the shared [camera](../research/experience.md) at 120 Hz and interpolate its pose with the chassis without additional engine lag.
In chase, measure from the axle midpoint projected onto the road at static ride height, following chassis translation in the air.
Place the lens 5.6 m behind and 2.05 m above that point for cars or 4.0 m behind and 1.85 m above for bikes.
Pitch down 8° relative to road grade and use 58° vertical field of view at 16:9.
Preserve vertical coverage on wider screens and widen vertically on narrow screens until both rear corners fit with 8% side clearance.
Keep the rear tires in frame and the roof below the horizon, with a clear view of the next stop line on approach.
Blend body yaw toward travel yaw from 3 to 18 m/s forward speed, limiting the shortest signed difference to ±18° and using body yaw in reverse.
Apply critically damped springs `a = ω²(target - value) - 2ωv` to height and unwrapped yaw with ω of 22 and 16 rad/s respectively.
Above 3 m/s, hold the last stable travel heading through spins exceeding 60° of sideslip until slip drops below 30° or the vehicle slows.
Follow 15% of bike lean up to 6° in chase and 35% up to 15° in cockpit, with a level horizon setting for both.
Sweep a 0.15 m sphere from the vehicle center at seat height to the desired lens, ignoring the player and retracting immediately to 0.03 m before contact.
Ease extension over 0.35 s and hide obstructing player meshes if the camera is forced inside the body.
Mount cockpit at each [vehicle's](../research/vehicles.md) authored eye point with 62° vertical coverage, keeping gauges, grips and fork movement visible.
Move the eye forward 30 mm per g of braking and outward 20 mm per g of cornering, clamping each at 1 g and smoothing over 100 ms.
Offer a fixed eye position and keep suspension pitch visible in either setting.
Mount nose view 0.1 m ahead of the foremost bodywork at 0.65 m static height, following chassis pitch with a level roll and 56° vertical coverage.
Apply mouse displacement at 0.12° per count or stick velocity up to 150°/s yaw and 90°/s pitch, limited to ±100° yaw and ±35° pitch.
After 0.6 s idle, recenter over 0.3 s, canceling on fresh input.
While looking back, cut to a rearward, unmirrored lens just beyond the tail at lamp height with 65° vertical coverage.
Keep the selected view updating underneath, restore it on release and clear temporal history on each cut.

## Instruments

Draw the canvas HUD after upscaling inside the intersection of the platform safe area and a 5% inset on each edge.
At 720 px on the short side, set speed in 36 px tabular figures with 18 px units and gear, scaled by short side and a 100 to 150% text setting.
Use [Public Sans Semibold](../research/identity.md#type-and-reuse) with its OFL notice, white with a dark outline and optional solid charcoal backing.
Anchor whole km/h from ground speed and the engaged gear, D for single speed or R for reverse, at lower right in chase and nose.
Drive cockpit gauges from the same values and offer the digital overlay when the cluster is hard to read.
Keep directions at upper left, wrapping the district below the arrow and distance on narrow screens.
Let drivers hide either readout independently and keep menus scrollable within the same bounds.

## Choosing and recovering a vehicle

Freeze the shared clock, traffic, signals and driving input in all menus and photo mode, using real time only for UI and camera controls.
Use arrows or D-pad to move focus, Enter or bottom face to accept and Escape or right face to cancel.
Show the six [garage names](README.md#garage) in key order with the active vehicle underlined and a thin rectangular focus outline.
Number keys focus the corresponding row immediately and confirmation swaps vehicles only once.
Cancel or reselect the current vehicle to restore the exact driving state.
On a change, place the new vehicle at rest in drive using the current lane pose if safe, otherwise use reset placement.
Cancel a reset hold on release or entry to a menu.
Use [traffic's recovery points](mobility.md) every 10 m, then a connected pullout and finally the reserved West Quay garage bay.
Keep the original vehicle until the [destination checks](performance.md) pass, then commit the swap or reset at a tick boundary and hold brakes until throttle.
Flush held menu actions before returning to driving and discard paused time from the simulation accumulator.
On focus loss or active pad disconnect, clear demands and feedback and require explicit Resume with controls neutral.

## Photo mode

Save the driving view and orbit the frozen vehicle around its center using mouse or right stick, with pitch from -15° to 80° above horizontal.
Dolly in and out with W / S or right / left trigger at 4 m/s from 0.5 to 15 m beyond the body surface.
Narrow or widen vertical field of view with A / D or left / right shoulder at 30°/s between 25° and 80°.
Reuse camera collision, suppress driving instruments and capture a clean output-resolution PNG with Enter or bottom face in the game's Saved/Screenshots directory.
Report write failures in the menu and restore the saved view on cancel without advancing the clock.

## Finding a road

Frame Crown's twin peaks from the island return, Kiln's cranes across the low span and Highbank's beacon above the north tunnel portals.
Follow the [high bridge boards](signage.md) eastbound, with a [3 m arrow](../research/streets.md#paint-and-exit-signs) over the Kiln through lanes and another over the Breakwater exit toward Seawall.
Offer optional drives via Breakwater to Kiln, over Highbank to Northline or through Lantern to West Quay, plus Clear route.
Route through the chosen district access lanes using A* on [traffic's directed graph](../research/traffic.md), minimizing legal travel time plus 4 s per lane change.
Use straight-line distance divided by the network's highest speed limit as the heuristic and exclude merges without enough remaining lane length.
Match by supported deck, heading and continuity from the previous lane, retaining the last match while airborne.
Show one Phosphor turn arrow, remaining lane distance and the signed district at least six seconds before the last legal lane change, or immediately for nearer turns.
After a missed turn, recompute once from the committed outgoing lane and silently clear guidance at the final access lane.
Leave every road available without checkpoints, timers, scores or completion prompts.

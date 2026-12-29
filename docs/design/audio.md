# Driving audio in The Racing Project

The driver should hear a tire begin to slide, a motor unload and the road open onto the harbor with the HUD hidden.
Keep sound playback in the [Unreal host](README.md) and take timing, contact and drivetrain data from the same simulation that moves the vehicle.

## Sample preparation

Create all original nonmusical effects with Sound only, including traffic, impacts and ambience.
Exclude music, voices, branded references, vehicle recordings and game extracts.
Record the generation prompt, source, redistribution rights, edits and file hash for each approved clip in the project asset inventory.
Prepare 48 kHz mono WAVs for positioned sources and reserve stereo for diffuse wind and city ambience.
Request isolated steady sounds without acceleration, gear changes, passing traffic or room reflections so the game can control each independently.
Cut 3 to 5 second propulsion loops on matching cycles, crossfade the seam over 30 to 60 ms and audition the cooked loop for ten repeats.
Reject audible pitch drift, rhythmic swells, clicks and beating between adjacent loops.
Match perceived level within each bank before applying the runtime gain curves.

## Physics to playback

Read engine and motor speeds, delivered torque, gear, body velocity and [wheel contacts](../research/handling.md#shared-grip) from the 120 Hz steps.
On the game thread, update persistent Unreal audio components once per display frame from interpolated state.
Advance slip envelopes for every intervening step and consume each discrete impact, crossing or shift once in simulation time order.
Ramp continuous parameters on the audio thread over 20 ms unless a cue specifies its own timing.
Use `ramp(a,b,x) = clamp((x-a)/(b-a),0,1)` below and apply all gain multipliers in linear amplitude.

## Powertrain

For combustion engines, pair a loaded loop and a trailing throttle loop at each speed anchor, with a single idle loop at the bottom.
Space anchors by a factor of 1.5 from the vehicle's idle speed up to redline, including redline as the final anchor.
Measure the steady firing rate of each take and trim its pitch to the target anchor before import.
Mute stopped engines and clamp running RPM to the sampled range for lookup.
For RPM between anchors A and B, set playback rates to `RPM/A` and `RPM/B` and blend by `t = log(RPM/A)/log(B/A)`.
Use equal power gains `sqrt(1-t)` and `sqrt(t)` for independent takes and keep the common loop playing across an anchor boundary.
Blend trailing to loaded with the same law using positive delivered engine torque divided by available torque at that RPM, clamped to 0 through 1 with zero for no capacity.
Follow the actual torque cut and RPM drop during a shift, leaving road noise continuous and triggering one short clack on engagement.

For electric drives, use separate traction and regeneration samples anchored at 10%, 20%, 40%, 70% and 100% of maximum shaft speed.
Apply the same two-anchor pitch and gain curves to absolute shaft speed, holding pitch at the lowest anchor below 10% and fading in over 0 to 10%.
Select regeneration only when the motor absorbs mechanical power, including in reverse, and scale each layer by delivered torque magnitude relative to its own limit.
Crossfade torque reversals over 50 ms through silence with no idle, artificial shifts or regeneration from friction braking.

| Vehicle | Source and character |
|---|---|
| Kestrel R | Place a dry, raspy exhaust behind the seats with a brighter intake in the loaded takes above half redline. |
| Alba GT | Use a soft reduction gear whir at each driven axle and a lower, grainier return sound under regeneration. |
| Vesper 12 | Layer a close mechanical exhaust with electric assist at its driven axle, trimming both by 3 dB when equally strong. |
| Halcyon | Use a sharper motor whine per driven axle and weight its position toward the wheel receiving more torque. |
| Kite 900 | Place the inline-four buzz beneath the rider and let the [upshift cut](../research/bikes.md#grip-and-drive) briefly expose the chain sound at the rear hub. |
| Wraith | Attach a muted belt hiss to the rear drive ring and let rear grip limits reduce regeneration directly. |

## Wheels, road and air

For each grounded tire use the existing longitudinal and lateral patch velocities `u,v`, rolling speed `Rω` and normal load `Fz`.
Set rolling gain to `ramp(1,25,hypot(u,v))` and scrub gain to `ramp(0.4,4,hypot(Rω-u,v))` with speeds in m/s.
This keeps a stopped bike quiet at lean and lets a spinning tire scrub before the chassis moves.
Weight each gain by `sqrt(Fz/(mass*g))`, sum squared contributions per axle and take the square root for playback at the weighted contact center.
Use one contact per bike axle, silence unloaded tires over 15 ms on contact loss and release scrub over 90 ms as grip returns.
Crossfade rolling tread into spray using the road's [surface wetness](../research/materials.md) at the contact, keeping scrub independent so wet paint reveals the actual loss of grip.
Sample the shared road data on the CPU and leave fine reflection detail in the shader.
Trigger a metallic tick on entry to a cover and a hollow thump on crossing a bridge joint, merging left and right hits within 30 ms on the same axle and feature.
Scale landing thuds by suspension compression speed from 0.4 to 2 m/s and body impacts by normal impulse divided by vehicle mass from 0.5 to 6 m/s.
Drive wind with `ramp(5,45,body speed)` in m/s, adding 3 dB on exposed spans and 4 dB at the rider's helmet.

## Listener and surroundings

Use the active camera orientation and position for the listener, with constant player gain inside 10 m and no Doppler on the player's own sources.
Over 180 ms on entering a closed cockpit, lower outside traffic and wind by 6 dB and sweep their low-pass cutoff from 18 to 4 kHz.
Reverse that blend on return to chase without restarting a loop.
Keep the [rider view](../research/experience.md#controls-and-camera) open and preserve steering feedback from the front tire in every view.
Pan nearby traffic from its interpolated pose, halve gain per distance doubling beyond 5 m and fade out between 60 and 80 m.
Give each audible traffic vehicle one combined road and motor loop, raising pitch from 0.8 to 1.2 as speed rises from 0 to 30 m/s.
Apply Doppler once using radial closing speed `c` in m/s with pitch factor `clamp(343/(343-c),0.85,1.2)`.
Blend quay wash, Kiln machinery and Northline rail rumble by distance to their actual waterfront, yard and track geometry, fading out over 120 m.
Use the occupied [road deck and portals](../research/streaming.md#city-layout) to ramp tunnel reverb send from zero to 0.35 over the first 15 m inside either entrance.
Reduce exterior ambience by 12 dB at full send, reverse the ramp on exit and allow a 1.2 second decay without affecting the ridge road above.

## Transitions and limits

On vehicle selection, fade driving audio out over 80 ms on the audio clock, pause loops and discard pending transients while the game clock is stopped.
Resume the same loops on cancel or release them on swap, initialize from the selected vehicle's first valid pose and fade in over 150 ms.
On relocation clear previous positions, portal sends and pending hits before playback to prevent a false pass or impact.
Start both quality levels at 32 simultaneous voices, reserving 16 for player loops, four for impacts and shifts, four for ambience and eight for nearby traffic.
Keep only the two bracketing anchors active per bank so even the hybrid fits with four combustion voices, four electric voices, six tire voices and wind.
Preload the selected vehicle's loops and shared contact sounds, reuse components and fade the quietest traffic first under pressure.
On the [bridge and tunnel drive](../research/experience.md#proposed-drives-and-acceptance-criteria), listen for distinct axle hits, uninterrupted shifts, clean portal exits and silent unloaded tires at both frame caps.
Record peak active voices, decoded memory, audio underruns and output peaks on each packaged Mac build, targeting zero underruns and at least 1 dB of headroom.

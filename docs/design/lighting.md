# Lighting Port Sable

The original West Quay night scene remains the visual reference.
After rain, the driver should see the dark bridge deck against the bay, warm pools under the lamps and two distinct red brake lights ahead.
The original art targets below guide [renderer](../research/rendering.md) tuning.

## Time and weather

By default, a drive starts at 00:40 just after rain.
One day takes an hour of driving, while [the weather cycle](../../Source/Nightspan/Drive/NSGame.cpp) repeats every 23 minutes and 30 seconds.
Clouds gather before the first drops and the road stays wet as the sky clears.

Press **T** while driving or open **Time & weather** from Pause.
Use **Tab** or **X** on an Xbox controller to switch between **Time of day** and **Weather**.
On the keyboard or D-pad, left and right change the hour or weather, and up and down adjust time in five-minute steps.
Weather options are **Clear**, **Cloudy**, **Drizzle**, **Rain** and **After rain**.
Press **Return** or **A** to freeze or resume only the selected setting.
The game saves each **Fixed** setting for the next drive.

For a matched pair of shots, enter [photo mode](driving.md#photo-mode) with **O** or D-pad down.
Press **T** or controller **Y** to set the time to 18:00 and choose **Rain**.
Traffic stays frozen and the camera keeps its framing.
Press **Esc** or **B** to return to the shot, then **Return** or **A** to capture it.
Repeat with **After rain** to isolate the effect of falling rain and cloud cover on wet pavement.

## Sky and color reference

The [sky material](../../Source/NightspanEditor/HarborSky.ush) blends the harbor stars and crescent into amber twilight and blue daylight as the sun rises.
By day fair-weather clouds are a layer with a flat base and round tops, sampled in twelve steps, so each has a bright side towards the sun and a grey foot.
Under a low sun and at night they are thin layers that take the colors of the sky, and the two blend while the sun is low.
They run together and fade into the haze towards the horizon, and thin streaks stand high above them, which fray out of a few tufts with clear sky between.
The clock moves the sun and cloud layers, while weather controls cloud cover and rain.
Thick clouds obscure the sun and soften direct light.
Rain thickens the fog.
The mist lies below the roofs, and a second, thin haze reaches far above them and sets the towers of the skyline apart by their distance.
At noon the sun has 4700 K under a bluer sky, so sunlit ground and walls look warm and the shade cool, and it falls to 2800 K towards the horizon.
Under a clear, high sun the haze only begins 220 m from the eye, so the next crossings are clear and the far skyline still fades, while a low sun and a storm keep their haze.
The [lighting host](../../Source/Nightspan/Host/NSLighting.cpp) switches one directional light between sun and moon when direct light reaches zero.
It tints a neutral sky cubemap so reflections do not retain an old sun position.
Lacquer, car glass and [house windows](buildings.md#windows) mirror the real sky instead, from a cube of 256 px that the lighting host films again once the sun has moved by 0.4° or the weather has changed.

For the original night look, leave a bright opening over the south harbor and gaps between the Crown prongs, bridge cables and crane booms.
Aim for 0.40 cd/m² at the southern horizon and 0.045 cd/m² at the zenith before exposure.
Light the haze above the skyline from below, pink over the streets and amber over the port, keep the sky overhead a dark grey blue, and let only a few faint stars through.
Use these district colors as references for white lights and sRGB emission.

| Location | Practical source | Color reference |
| --- | --- | --- |
| West Quay and Breakwater | Ferry windows, floodgate work lights | 3000 K, 5000 K |
| Crown and Lantern | Silver office windows, hotel canopies, lacquer shop tubing | 4800 K, 2700 K, `#FF6048` |
| Kiln and Helix | Crane floodlights, walkway panels, mast trim | 2400 K, 4500 K, `#54D9E8` |
| Northline and Highbank | Tunnel strips, porch lights, ridge beacon | 4000 K, 2700 K, `#FF3828` |

## Exposure and film response

One unbound post process volume meters the road most strongly between 25% and 75% of frame width and 45% and 70% of frame height.
The exposure range rises with daylight and falls under heavy cloud.
By day the eye opens in the shade of a street and closes on a sunlit one.
How far it closes follows from the share of the next 55 m of road that the sun reaches, which short rays through [the surroundings](#light-of-the-surroundings) tell, so a bright square behind a bridge does not darken the road below it.
What lies more than 1.3 stops above middle grey over a large area is then developed with half the contrast, by local exposure, which keeps the sky blue above a street in the shade and leaves the shade and sunlit ground as they are.
By day the same happens to large areas more than one stop below middle grey, so the ground under a deck is a dark grey and not black, while small shadows keep their depth.
At noon sunlit asphalt should land between 125 and 160 of 255, a freshly painted white line between 215 and 235 and less than 1% of the picture over 240, under a clearly blue sky.
Apart from tar and cracks no asphalt may return less than 2.3% of the light, not on a lot, in a yard or on a garage roof, because anything darker looks like a hole as soon as it lies in the shade.
At night the range stays where the original design had it, so give a dark wall light from a lamp, a sign or the sky and not from the exposure.
White balance shifts from 4300 K at night to 6500 K by day as bloom intensity falls from 0.54 to 0.31.
After tonemapping, the [frost material](../../Source/NightspanEditor/PostEffects.h) blurs the scene only inside rounded menu panels.

When balancing fixtures, read scene luminance before tonemapping in Pixel Inspector and account for pre-exposure once.
Dim an overexposed source at its material before changing the shared film curve.

## Fixtures and reflected color

The original night design sets these targets for fixtures, signs and vehicle lights.

Start the [street fixtures](streets.md#lighting-and-distance-budgets) at 14,000 lm with inverse-square falloff and use the street plan for placement, temperature and cone geometry.
Use the [roadway IES reference](../research/materials.md) to shape the vertical falloff and check the footprint along and across the lane.
Keep garage downlights at 1800 lm and 3000 K with a 30° outer half-angle.
Keep a visible lens, housing and support at each source and preserve average emitted energy in distant fixture and window masks.
Build Lantern signs from original lettering with a lit tube core, dim colored sleeve, dark backing and visible mounting brackets.
Start at 35 cd/m² on tube faces, 8 cd/m² on paper panels and 2 to 6 cd/m² in occupied windows.
Use the same linear tint and on/off state for each sign and its spill, including when the sign leaves the camera frustum.
For a sign 3 m above the pavement, aim a 6 m radius unshadowed spot down and out from the lower edge toward the nearest curb.
Start at 120 cd on axis, a third of what a street lamp gives, mix the color with 60% white and trim the cone to the storefront bay so the adjacent lane stays darker than the lettering.
Reject cones intersecting a wall or another deck and bake the blocked footprint into the receiving surface instead.
Keep a faint diffuse footprint in the road mesh for distant signs and crossfade that contribution against the nearby spot to avoid double lighting.
Use the wet surface's specular response for the moving highlight and keep the footprint free of mirrored text.
Fade the light of street lamps and signs out as daylight takes over, so the road keeps its own color at noon.
The pools they paint on the ground and on walls, all made by `glow()` in [NSMesh.h](../../Source/Nightspan/Drive/NSMesh.h), go out with them, or they would show as brown spots wherever a deck keeps the sun away.
Do the same with the tail lamps of every vehicle, or they paint two red patches on the road behind it at noon.
At night let them lay one soft red haze on the road, from below the bumper to 4 m behind it, three times as bright under braking and never with an edge.
Join the player's 4300 K low beams in one shadowed light at the nose, 1.2 m above the road for cars and bikes alike.
Give every ray the strength for the distance at which it meets the road: about 25 lux from 5 to 12 m, 10 lux at 25 m, and nothing past 65 m or beyond the soft sides.
Skip the inverse-square falloff so that no ray exceeds about 260 lux and a car ahead does not burn out.
Keep light above the cutoff to 2% so a crest or braking car interrupts the beam, and let the cutoff lean with a bike.
Use the [driver-eye return model](../research/streets.md#headlamp-return) for markings and [low boards](signage.md), including in chase view.
Bind running and brake masks to the same [vehicle state](../research/vehicles.md) at every distance and start with a 4:1 brake-to-running luminance ratio.
A lens is far brighter than the picture can show, so `glare()` in [NSMist.cpp](../../Source/Nightspan/Drive/NSMist.cpp) puts a glare around every lamp that shines at the eye.
Keep it smaller than the car and faint enough that the shape of the car and the road beside it stay in view.
On a wet road it also lays the streak from below the lamp toward the eye, bright where a slightly tilted facet mirrors the lamp, and ends it where the road ends.
Keep signal lenses tied to the [junction clock](../research/traffic.md#junctions-and-signals) and leave dark backing visible around the active aspect.

## Water on the road

The road uses [Asphalt 025 A](../sources/surfaces.md) with [025 C as the wet reference](../research/materials.md#cc0-sources).
The [road materials](../../Source/NightspanEditor/AuthorCityCommandlet.cpp) combine `RoadWetness` with a shelter mask on asphalt, lane paint and concrete.
Wet asphalt darkens and loses roughness, and so does concrete that faces the sky.
A broad runoff pattern flattens detail normals in pools while exposed grit and worn paint break up reflections.
Wheel tracks are worn hollow, so they darken the dry road and hold the water longest on the wet one.
Give every pool a shore, because a film that thins out evenly makes the whole road look like one sheet of plastic.

Rain intensity controls falling streaks, while pavement wetness controls spray from traffic and [grip](../../Source/Nightspan/Drive/NSDynamics.cpp).
In **After rain**, the drops stop but traffic still throws spray and painted lines remain slippery.
As the road dries, spray fades and grip returns.

## Fire, smoke and white water

Every flame, puff of smoke, splash and fan of spray is a handful of torn puffs that face the lens, built in [NSFire.cpp](../../Source/Nightspan/Drive/NSFire.cpp), [NSSplash.cpp](../../Source/Nightspan/Drive/NSSplash.cpp) and [NSMist.cpp](../../Source/Nightspan/Drive/NSMist.cpp).
Their place follows from the time alone, so nothing is stored between pictures.
The player's tires leave skid marks on pavement and kick up water in the speedway lake.
A damaged motorcycle smokes and burns at its engine, below the tank.
The [noise](../../Source/NightspanEditor/TornNoise.h) in the spill and shade materials eats into each puff from the rim as it ages.
A mesh asks for it through `torn()` in [NSMesh.h](../../Source/Nightspan/Drive/NSMesh.h), and everything else on those two materials looks as before.
White water carries no light of its own, so its color comes from `airLight()`: the sky, the street lamps within 24 m and the lamps of the car.
In the harbor, water stays blue-green for as long as it holds together, and turns white where it breaks into drops.
Whatever flies between the lens and the car thins out, so one sees it float and go down.
Fire covers what is behind it as well as adding light, so it also shows against a bright sky.
One lamp over the engine bay flickers with the flames and lights the car and the road below it.
Fountains and fire drums stand still in the city mesh, and the noise runs along them in the material at no cost to the processor.

## Northline portals

On the approach, [rain exposure](../../Source/Nightspan/Drive/NSQueries.cpp) falls from full at 10 m to zero at 4 m from the portal.
The bore stays dry.
The eye adapts over the first 30 m inside, without dimming the sky beyond the portal or the road above.
The player's beams dim in daylight and brighten in rain and inside the tunnel.

The original design calls for continuous 4000 K strips with at least 5 m clearance and steady illumination along both walls.
Sample strip illumination every meter along the pavement and lower walls when tuning the mesh.
With headlights off, sample bare pavement every 5 m at lane centers and both wheel tracks from the approaching driver's view.
Target [2.5 cd/m² mean luminance](../research/streets.md#neon-and-tunnels), mean/minimum ≤2 and maximum/minimum ≤3.5.
Keep the lower 2 m of each wall at ≥40% of mean road illuminance and carry ≥0.85 cd/m² mean road luminance for 174 m beyond each portal.
Blend the approach fixtures into the strips over the last 30 m to avoid a black band at the entrance or white flare on exit.

## Light of the surroundings

Streets, walls and signs light one another, and whatever hangs over a street hides part of the sky.
[The surroundings](../../Source/Nightspan/Drive/NSSurroundings.h) keep both on a grid of points 4 m apart that reaches 256 m around the driver.
Each finished tile hands over its shape in blocks of 2 m, with the mean color, glow and lamps of every 4 m.
A background thread sends short rays from the points through those blocks for about 4 ms per picture, first where the car is heading and only where something is there to light.
Every pass makes a point smoother, and a change fades in over twelve pictures.
Three small volume textures hold the result: the color that comes back, the direction it comes from and the part of the sky that is hidden.
Every lit [material](../../Source/NightspanEditor/AuthorCityCommandlet.cpp) reads them at the pixel, so a red shop front colors the pavement and a tunnel is dark without any special case.
Lamps under a roof count all day, those of the street only as far as they are lit.
No other light fills in for them, so a dark corner needs a lamp or a brighter wall.
At night the open sky glows faintly like the one over a lit city, so a wall that no lamp reaches is dark but not black.
The loading screen waits until everything within 100 m is known.
Whatever nearly touches something else shades that light too, which the grid is too coarse for: the engine finds such places in the picture and dims them.
It dims by `AmbientOcclusionStaticFraction` and counts the hidden part of the sky once more, so opaque materials divide their emission by that part.
People are too thin for either, so each has a card on the ground on which `Grounded()` draws the part of the sky that a body hides.
It reads the depth behind the card, so the shade follows a slope, ends at a curb and stays below whoever jumps out of the way of a car.
In the sun it is fainter, because the points also keep how much of the light on open ground comes straight from the sun.
The shadow map of the sun starts a hand's breadth from whatever throws the shadow, and a trace of 35 cm through the picture fills that gap.
Every camera needs ambient occlusion for this, also those of the mirrors.
Compare a change against rays through the real triangles: the visible part of the sky should stay within 0.1 on average and the returned light within half a stop.

## Lighting presets

| Resource | Core | High |
| --- | --- | --- |
| Player shadowed spots, conventional maps | 1 combined, 512 px | Up to 2, 1024 px each |
| Road and sign light slots | 6 road, 4 sign | 12 road, 10 sign |
| Nearby traffic with light and spray | 1 vehicle | 3 vehicles |
| Reflections | Screen space reflections (SSR) 1 | SSR 2, a street cube of 128 px around the player for lacquer and glass, and planar reflections on eligible wet streets |
| Cockpit rear display | 320×80, up to 15 Hz | 640×160, up to 30 Hz |
| Directional shadows | Sun, to 46 m | Sun to 250 m, moon to 100 m |
| Fog | Height fog starts at 40 m, at noon at 220 m | Volumetric fog starts at the camera, at noon at 220 m |

Both presets keep the engine's dynamic global illumination off and use the [light of the surroundings](#light-of-the-surroundings) instead.
Manual changes to time or weather prompt the [scene](../../Source/Nightspan/Host/NSScene.cpp) to refresh the rear display and vehicle reflections when active.

## Tuning and validation

Rank lights by deck, distance to the visible road and projected footprint, retaining incumbents until a challenger scores 20% higher.
Fade a released light out over 0.2 s before reusing its slot and keep the player allocation independent.
Use the direct light highlight when an offscreen sign drops out of SSR.
Shade signs and vehicle lamps in the clustered pass and street lamps one by one, because the clustered pass skips ambient occlusion.
Leave local lights out of the planar reflection, where the signs themselves carry the picture.
On Core GPU overruns disable SSR first, then spray and traffic beams, keeping direct sign spill, lane return and brake masks.
For memory pressure drop distant texture mips and compare a Core cook without mesh distance fields against the shared cook.
Use [playback](playback.md#options) to repeat the same approach at noon, dusk and night with fixed weather.
At 50 km/h follow a braking car from Lantern through Northline in cockpit and chase views, then repeat with bloom and SSR off.
Reject merged brake lenses, disappearing lane edges, light leaking through decks or a flash when a sign leaves frame.
Compare [packaged p95 frame time and peak footprint](../research/performance.md) with the targets of 33.33 ms and 4 GiB on Core or 16.67 ms and 12 GiB on High.

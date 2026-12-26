# Coachwork

Each vehicle should be recognizable by its unlit outline from above and by its running lights from behind.
Use the [garage](README.md#garage) dimensions and the simulation's axle, tire and suspension data for every view.
Build all panels, markings and instruments from original C++ geometry and masks without external models, badges or game assets.

## Build the shell

Use the [geometry reference](../research/geometry.md#scale-and-motion) origin on the ground halfway between axles, with +X forward, +Y right and +Z up.
Place that origin at `((0.5 - F) × L, 0, -h)` relative to the mass center using the [dynamics parameters](dynamics.md#vehicle-parameters).
Work in meters until Unreal upload and measure front overhang from the front axle to the nose.
Subtract wheelbase and front overhang from total length to get rear overhang.
At the nose, axles, glazing ends, roof peak and tail, specify half-sections through the centerline, crown, shoulder, belt, sill and floor.
Join corresponding points along X with slope-limited cubic curves and sample extra rings where the chord misses the curve by over 2 mm.
Bridge adjacent rings with indexed triangles, negate Y for the opposite side, reverse mirrored winding and share centerline normals.
Split the cabin, fenders and lower body into separate patches wherever an opening changes the section topology.
Leave holes between boundary loops for vents, return the edges inward 25 mm and connect visible through-ducts to their exits.
Trace wheel wells around the tire envelope through full steering and travel with 15 mm clearance, then close the underside around the suspension mounts.
Use 3 mm panel gaps with recessed dark floors and 2 mm edge bevels to catch passing lights.
Derive normals from surface tangents, split vertices at hard edges and UV seams, and preserve tangent handedness on both sides.
Cache fixed geometry by vehicle and detail level, grouping by material and pivot so only transforms and material parameters change during a drive.

## Kestrel R

From above, pinch the vermilion doors to 1.72 m across and flare to full width over the rear axle.
Start the wedge 0.86 m ahead of the front axle and run a rising crease from the low nose into a triangular intake behind each door.
Bridge the roof to the rear haunches with two hollow buttresses flanking a louvered engine cover.
Set shallow white blades under the front fender lips and recess the center intake 90 mm behind a projecting lower lip.
Stack two red slots per side above a black mesh recess, twin heat-shielded exhausts and three open diffuser channels.
Fit five split spokes, exposed rear half-shafts, two bolstered seats, a stitched round wheel and a central tachometer with a moving needle.

## Alba GT

Carry a 1.42 m wide graphite roof forward over the pearl body and taper it into a single curved rear window.
Give the nose 0.90 m of overhang and draw one continuous arc from the windshield base to a short turned-up tail.
Keep the battery sill 160 mm deep and suspend a body-colored eyebrow over the upper quarter of each rear wheel.
Wrap white corner lamps down the sides of a closed front panel and reveal angled cooling fins inside the low intake.
Follow the deck lip with a single red arch and place the brake segments below its ends above a ribbed battery guard.
Use flat wheel discs with six swept openings, four visible headrests and a horizontal instrument strip with a signed power and regeneration meter.

## Vesper 12

Taper the exposed carbon canopy to a point between two deep teal rear fenders and leave a 180 mm wide channel on each side.
Project the splitter 1.02 m ahead of the axle and lift the side skin clear of the floor behind the front wheels.
From the front, frame the raised center nose with two open tunnels and stand three short white light bars over each inlet.
End the tunnels in tall rear outlets edged by inward-sloping red lamps that remain visible through the airbrake's full stroke.
Hinge the 1.32 m wide airbrake at its leading edge and raise its trailing edge from flush to 55° with simulated deployment.
Expose bronze ten-spoke wheels, inboard rocker links and a high central exhaust above the diffuser.
Set two low shells against the battery spine and mount shift paddles and a segmented rev display behind the squared wheel.

## Halcyon

From above, cut the violet-black nose and tail corners back 240 mm and inset a narrow faceted canopy between parallel shoulder rails.
Use 0.96 m of front overhang, a level beltline and a deep recess separating the upper door from the battery skirt.
Recess two white projectors beneath a continuous brow and cut a rectangular air passage through each outer corner.
Slot two 650 mm stabilizers into the rear shoulders and rotate them upward about longitudinal hinges to 65° at full deployment.
Place a tall red bracket outboard of each hinge and leave a dark gap between the two rear motor housings.
Use four broad vanes per wheel, copper cooling lines, a hooded speed display and separate left and right motor torque indicators.

## Kite 900

Use the front tire radius as front overhang and extend the pointed tail 20 mm past the rear tire.
From above, swell the red tank to 380 mm across, cut knee pockets down to 240 mm and taper into a cream seat surround.
Raise the seat from 0.82 m to a hollow tail at 0.98 m and expose four curved headers merging into a low right silencer.
Divide the front fairing with a triangular intake below a clear screen and place one swept white lamp on each cheek.
Outline the tail opening with two rising red strokes and leave the rear tread, chain, sprocket and offset damper visible below.
Turn the clip-ons with the fork, move the chain texture by sprocket travel and spin three paired spokes inside twin front rotors.
Mount the tachometer above the top clamp with a gear window, lever pivots, knurled grips and a visible brake reservoir.

## Wraith

Run the front mudguard 5 mm past the tire, end the bike at the rear tread and split the warm titanium shell around a 90 mm central slot.
In profile, bridge the finned battery case to a cantilevered 0.76 m saddle, leaving daylight above the rear swingarm.
Frame a white headlamp with two recessed cyan optics and carry the fork shrouds down to the front wheel's inner ring.
Use concentric enclosed drive rings with an open center, a fixed inner carrier and a rotating outer tire bed on each wheel.
Attach the front carrier to the fork lowers and the powered rear carrier to the swingarm, leaving a 6 mm dark seam at each rotating interface.
Cap the two tail spars with vertical red strips and tuck a separate brake lamp under the seat between them.
Fit swept bars with short levers and recess a speed readout and regeneration arc into the bridge between the grips.

## Street cars

Draw the traffic, the parked cars and the wrecks from the fourteen bodies in `streetBodies()`, and keep length, width, wheelbase, mass and hull of the four `streetChassis` styles untouched.
Pick the body from the car's ID through a weighted table, so every computer in a room sees the same car without sending a word more.
Give compacts four bodies, vans four, taxis two and sedans four: hatchback, crossover, pod, old hatchback, panel van, pickup, box truck, shuttle bus, new and old cab, sedan, old chrome sedan, electric fastback and wagon.
Describe a body by its plan, seams, glass line, posts and lamps, and sweep the sheet around that plan instead of stacking boxes.
Round every corner of the plan, tuck the cabin in above the belt line and crown the hood and roof, because flat faces reflect one flat patch of sky.
Run a shoulder line from the headlamp to the tail lamp as a narrow ledge with hard edges, because a side without one looks like soap.
Cut gaps for doors, hood and lid into the sheet itself, about a centimeter wide and in darkened paint, because a black hairline breaks into dots at 20 m.
Sink the lamps into a housing with a bowl, a reflector, ribs and an amber blinker, and keep the lit parts on the same places by day and night.
Lay a lit strip at least two millimeters above the dark one, since two on one plane break up.
Give every body a badge, a name of its own on the lid, wipers and a framed grille, and the old ones a strip along the doors.
Hang the wheels in dark wells behind rolled arch lips, with five kinds of rims, a shoulder on the tire and a brake disc behind the spokes.
Give each car a clean share from its ID that lays dust along the sill and behind the wheels, make every other paint a plain enamel and fade the color of the old bodies.
Leave the windows open to a dash, wheel, seats and driver as far as 130 m, seat nobody in a parked car, and paint the glass dark beyond.
Draw that glass from the outside only with `Surface::Pane`, whose shelter value says how much it darkens the cabin.
Let paint and windows mirror the sky and street films of [lacquer and glass](#lacquer-and-glass) like every other car.
On High, let the two nearest steps cast sun and headlight shadows.
Keep company names and taxi signs invented, and give each car a plate number from its ID.
Step from the full shell to three simpler ones at 46, 130 and 500 m, build a new step on a worker thread and hand at most one to Unreal per picture.
Give parked cars the second step near the road and the last one far away, since the city tile holds them.

## Lacquer and glass

Mirror the surroundings once, in the material: [Mirror.ush](../../Source/NightspanEditor/Mirror.ush) reads the sky and the street from two small cubes and weighs them by angle, 4% from straight above and all of it at a grazing look.
Show as much of that image in dry lacquer as the lamps see of the clear coat, about two thirds, and all of it in the wet, or a red deck turns pink under a bright sky.
Tint the sky with the color of the paint up to about 75 degrees from straight above, and let it fade to white at the shallow edges.
Then a deck keeps the hue of the flanks in the chase camera, and white, gray and black stay neutral.
Take the blue out of that sky for red, orange, yellow and green paint, whose flakes would turn wine red into purple in the shade.
Keep edges under a centimeter dark or rough: a bright strip a pixel wide turns into dots that flicker.
Set the material's ambient occlusion to 0 there, so that the engine does not lay its own neutral sky on top, and add the even light of the sky by hand.
Meet the reflected ray with the road and a wall 15 m away before reading the street cube, so that buildings slide along the flanks instead of jumping with each new film.
Blur the clear coat by its own roughness and the metal flakes below it by theirs, which lets a polished coat lie on a broad glow.
Fall back to an even skyline 60 to 90 m from the player and on Core, where nobody films the street, as high as the [light of the surroundings](lighting.md#light-of-the-surroundings) leaves the sky open there.
Turn the windows of the driver's cars into `Surface::Pane`, a whole piece of glass at a time, and cut away the painted skin that runs on below them.
Seat a driver in helmet and gloves at the wheel in the same furniture the cockpit view uses, moved in where a canopy is smaller than that cabin.
Give the windscreens of the motorcycles the same clear glass, which the rider does not see from behind.
Cut the rider's leathers as smooth limbs that end round inside each other, so that no pose opens a gap, and sew panels in the color of the motorcycle, hard protectors and reflective strips onto them.
Leave the back of the helmet with one stripe, because two marks beside it already look like a face.
Paint a panel on the outside only and leave its back black, for cabins and wheel arches.
Darken the road below a car most between its wheels, with a soft rim around the sills, and let that shade fade as the car leaves the ground.
Lay that shade on whatever the tires stand on, also off the street, and above the glowing marks of a garage and a race start, or the car seems to float.
Make the floor pan black metal, which reflects nothing, and end it where the bumper hides it from the chase camera.
Lay plates, wheel arms, and the exhaust or the battery and its cables on that floor, a few centimeters deep and away from the bumpers, so that a car on its roof is no black box.
Behind a bumper that came off, show the beam, ribs and liners with the radiator, the silencer or the drive unit, and under a lid that sprang open the engine, the drive unit or the spare wheel.

## Buses and trucks

Draw the city buses, the trailers and their tractors in `NSHaulage.cpp`, and stand them wherever a yard, a depot or a paddock needs something big.
None of them drives, so let the place that parks one keep its own solid box, and draw nothing outside it but mirrors and lamps.
Sweep every wall around a plan with round corners, roll its upper edge into the roof, and lean the windshield back.
Glaze the buses with see-through panes, and put a low floor, blue seats, yellow poles, ceiling lamps and the driver's place behind them.
Paint the city's own fleet in bottle green under cream, with a few oxblood, slate and ochre buses on loan, because a yard in signal colors looks like a toy box.
Give the trailers five loads: plain box, curtain with straps, cold box with its cooler, tanker and flat bed with a folded steel container.
Let road film rise from the sills and darken the tails, and give each vehicle its own share of it.
Build the vehicles of the apron from the same rounded covers and the same scaled wheels: fuel truck, stair truck, belt loader, tug and ground power.
Keep their lamps and amber beacons lit, because they work through the night.
Keep two bodies of each vehicle in the nearest tiles, and swap a group of them to the plain one once the camera is more than 60 m away, because nine buses in front of you cost more than 1 ms extra otherwise.
Give the plain body the same outline, glass, seats, lettering and lamps, and leave only what is thinner than a pixel at 60 m to the full one: frames, seams, handles and the round of the wheels.
Beyond 192 m keep only the walls, the glass, the lettering and flat wheels, because those tiles hold more vehicles than the near ones and showed every plain body at once.
Put freight wagons on the sidings in the same file and in the same three steps: a closed one with sliding doors, a tank wagon and an open one with coal, gravel, sand or ore.
Stand them on two bogies with springs and axle boxes, end them in buffers, a hook and a brake hose, and give every side its ribs, because a painted box on rails is the first thing that looks like a toy.
Put blue night sleepers with bunk windows, vestibule doors and bogies at the platform of the night train.

## Containers, stalls and machines

Draw every shipping container with one function in `NSHaulage.cpp`, from the stacks in the harbor to the one on a flat-bed trailer, so that all of them get folded walls, corner castings, door bars and a number at once.
Fold the walls for real in the nearest tiles, paint the folds from the middle distance, and keep only walls, frame and lettering beyond that.
Give everything that stands free on a street a real back: kiosks a staff door, a downpipe and a cooler on the roof, parcel lockers hatches and a meter, generators a skid, three doors and a silencer.
Build straw bales from pressed layers with two straps, and fruit crates from slats with the fruit visible between them.
Keep all of it inside the solid boxes that were there before, because no wheel may notice the difference.

## Boats and the sky train

Describe the hull of a ferry, a launch and a lifeboat with one `Lines` in `NSHaulage.cpp`: length, beam, height of the rail, sheer, rake and keel give every point of the skin.
Put the inside of the bulwark on the same lines, so that it never shows through a flared bow.
Build harbor ferries in three lengths with a saloon, a bridge, benches, rafts and tire fenders, and give each her own name.
Keep the windows of ferries and of the sky train dark by day and lit at night.
Bend the plates of the liner, the yachts and the car ferry between their ribs, so that no hull shows a corner where a ship has none.
Turn the ship on the slipway from stern to stem in one function, with a raised counter over screw and rudder, a bulb at the bow, and one stretch of bare primer where the last section went in.
Leave the solid boxes of all quays and ships as they were.

## Motion and night finish

Revolve tire and rim profiles around local Y with 64 angular segments up close and 24 at distance.
Start with front/rear tread widths of 245/305 mm for Kestrel, 255/255 mm for Alba, 265/315 mm for Vesper and 275/295 mm for Halcyon.
Use broad tread flats and rounded edges on cars and match the [bike contact profile](../research/bikes.md#grip-and-drive) through lean.
Cut directional grooves into the tread normal mask and add a molded sidewall ridge and a valve stem to show slow wheel rotation.
Interpolate suspension and steering before local wheel spin, rotating hubs and discs while keeping calipers fixed to the uprights.
Connect control arms to the moving hubs and telescope fork tubes and dampers between their actual attachment points.
Multiply each aero hinge's maximum angle by its interpolated deployment fraction from dynamics.
In the cars, recess side glass 8 mm into rubber seals and leave the headrests, binnacle and steering rim visible through the windshield.
Anchor rider hands to grips, boots to pegs and hips to the saddle through lean, releasing one boot to reach the ground at rest.
Use [paint guidance](../research/vehicles.md#night-detail-and-cost) with 0.35 base roughness, 0.10 clear coat roughness and 0.72 tire roughness.
Keep flake noise off the coat normal, fade it below pixel scale and use one smooth normal on the lower tier.
Recess reflectors 20 mm behind lenses and mask white beams, red running and brake lights, amber indicators and applicable white reverse lamps independently.
Drive brake segments from the simulation's braking signal: dim after dark, bright under braking and unlit by day, separate from the running pattern.
Let the tail lamps redden the grille, pipes, diffuser and paint around them, faintly after dark and strongly under braking, because a rear that stays black beside a bright lamp looks unlit.
Work that light out once for each vehicle and store it in its corners, so that it costs no lamp.
At distance remove cabin stitching, tread relief and fasteners before simplifying wheel shoulders, lamp outlines or open ducts.
Sweep a strip light over both flanks to find pinched highlights and inspect the underside from chase height over a crest.
At 25 m behind each vehicle in a wet tunnel, the brake pattern must remain distinct from the running lights and their reflections.

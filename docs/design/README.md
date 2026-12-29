# The Racing Project

These are the design plans for Port Sable.
The [player guide](../../README.md) covers the current build, controls and Mac setup.

The drive starts on the west quay of Port Sable, a fictional Pacific harbor after the rain.
A driver should be able to spot a landmark from a bridge, find a way to it without opening a map and discover a better road back.
There is no race countdown, objective feed or mandatory route.
All cars and motorcycles are available from the start.

## One city

The coordinate system is meters, X east, Y south, Z up.
Heading zero points east and positive yaw turns right.
Road surfaces and vehicle poses live in this coordinate system until the Unreal adapter converts to centimeters.
Drive on the right.

The city fits roughly 6.4 by 5.4 km.
The harbor opens south.
West and east shores are built up and connected by a continuous north bank.
Use real distances for braking and cornering, then compress repetitive blocks.
Give each district a skyline silhouette, a curb detail, a palette, a reason to visit and multiple ways out.

| District | Approximate center (X,Y) | Look and role |
| --- | --- | --- |
| Crown | -1450, -350 | Financial district, double-pronged high rise, hotel canopies, cool silver and amber |
| Lantern | -1740, 590 | Old market, narrow service roads, midnight diners, red lacquer, ivory paper signs |
| West Quay | -1160, 1100 | Ferry terminal and garage, ship lights, wet brushed metal, bridge view |
| Breakwater | 0, 1330 | Mid-harbor island with a perimeter road, flood gates, service ramps and radar |
| Kiln | 1540, 670 | Working port, containers, yellow cranes, long arterial and rail gantries |
| Helix | 1600, -650 | Research campus, elevated walkways, long corners, distant orbital mast |
| Northline | 120, -1350 | Rail hub, cross-harbor bypass, terraced housing and tunnel approaches |
| Highbank | -1100, -2020 | Ridge road, sharp bends, residential overlook, red beacon and retaining walls |

The main high bridge crosses from West Quay to Breakwater.
A lower span runs to Kiln.
A twin-direction mountain tunnel takes through traffic across the north side, with a high road over the ridge.
A secondary channel crossing and a connected outer route keep the network useful after a missed turn.
Keep traffic moving through real graph junctions, with visible synchronized signals on important intersections.
The built network has 179 junctions and 312 road segments.
Its 115.8 km of centerlines count each segment once, including the shared approaches of 20 ramps.
Excluding the parts of forks that share pavement leaves roughly 114.7 km.
The network spans 5.8 by 4.65 km with 132 m of elevation change between its lowest and highest points.

## Garage

The seven [road garages](../../README.md#garage) offer 30 cars and 26 motorcycles.
Choose one of 26 planes only at Skyport's [Hangar 3](../../README.md#flying) and one of 26 boats only at [West Quay Dock](../../README.md#boats).
The [vehicle references](coachwork.md#vehicle-references) list the most recent additions by class.
The table below covers the nine road vehicle shortcuts.

The first six vehicles are fictional.
The three [hypercars](hypercars.md) are unofficial models built with original geometry.
The Mission S dimensions, drivetrain and performance are estimates.
All dimensions below are in meters.

| Key | Vehicle | Kind | Length / width / height | Wheelbase / track | Character |
| --- | --- | --- | --- | --- | --- |
| 1 | Kestrel R | Mid-engine coupe | 4.48 / 1.96 / 1.17 | 2.60 / 1.60 | Vermilion wedge, naturally aspirated, rear drive, rear buttresses |
| 2 | Alba GT | Electric touring fastback | 4.86 / 1.99 / 1.36 | 3.02 / 1.67 | Pearl, graphite roof, strong regenerative braking and all-wheel drive |
| 3 | Vesper 12 | Hybrid hypercar | 4.59 / 2.01 / 1.15 | 2.72 / 1.66 | Deep teal, carbon canopy, active airbrake and high-speed aero |
| 4 | Halcyon | Future interceptor | 4.76 / 2.04 / 1.19 | 2.88 / 1.69 | Violet-black, electric torque vectoring, deployable stabilizers |
| 5 | Kite 900 | Supersport | 2.06 / 0.72 / 1.14 | 1.42 / 0 | Red and cream, inline-four, rider leans with the bike |
| 6 | Wraith | Future motorcycle | 2.27 / 0.79 / 1.08 | 1.63 / 0 | Warm titanium, electric, enclosed drive rings and cyan optics |
| 7 | McLaren P1 | Hybrid hypercar | 4.588 / 1.946 / 1.188 | 2.67 / 1.61 | Rear drive, twin-turbo V8 and active rear wing |
| 8 | Porsche Mission S | Mid-engine concept | 4.65 / 2.04 / 1.185 | 2.75 / 1.674 | Rear drive, high-revving engine and seven gears |
| 9 | Lamborghini Aventador SVJ | V12 coupe | 4.943 / 2.098 / 1.136 | 2.70 / 1.72 | All-wheel drive with a rear torque bias |

## How it runs

The Racing Project uses the `Nightspan` C++ module in Unreal Engine 5.
The host has a minimal startup level, a game mode, a possessed pawn, a camera, a scene component and a canvas HUD.
Use a single C++20 simulation and scene library in the game module.
The road graph, vehicle parameters, district definitions, rigid body state, camera, traffic, geometry and HUD have one owner each.
The same library can run without the editor for scenario playback, mesh inspection and driver input checks while assets are being authored.
The Unreal host supplies native input, mesh upload, materials, lighting, audio, platform settings and presentation.

Use a 120 Hz simulation step and interpolate for the display.
Render one player vehicle and a few nearby cars in detail.
Limit level changes and shader permutations, and cap collision and traffic costs separately from the drawing distance.
Use a shared game clock with an explicit paused state during vehicle selection.
Keep road collision resident independently of visuals.

## How it should feel

The camera sits low enough to read the rear suspension and high enough to see over a braking car.
Braking dives the nose, throttle lifts it, and an abrupt reversal rolls the body through neutral before it settles.
Lateral grip falls off gradually enough for the driver to recover.
A rider leans with the bike, hands on the grips and boots on the pegs.
The first grip test is a steering reversal across wet lane markings, then a descent into a downhill braking zone.

## Visual standard

Use the rain as a surface treatment.
Wet roads need uneven reflection, patched tar, recognizable markings, gutters and metal covers.
The road should stay darker than the signs.
Keep the scene readable with practical street lamps, lit windows, taxi lamps and headlights.
The brightest lights should have visible sources and reflected color.
Large cool shapes and warm foreground detail carry the view when signs are off screen.
Keep HUD elements sparse and crisp, with no gradients, pills, decorative numbering or unnecessary prompts.
Frosted glass separates the menu buttons from the street scene.
The [City atlas](../../README.md#city-atlas) shows all ten district waypoints and reveals buildings and lane markings as the driver zooms in.

### Plants, hills and ground

Every plant is a [picture of real leaves or needles](../sources/foliage.md) on bent sheets that let sunlight through and sway with the wind.
A leaf keeps its natural size on a small tree and on a large one, and a crown gets darker towards its middle.
A fir is whole pictures of a tree crossed at the trunk, and right beside the pass it has limbs of its own within 192 m.
A street tree has one connected crown with a dark inside, and grass grows in its bed.
Park trees come in four forms: round, narrow like a poplar, broad on several limbs, and a light birch with a pale trunk.
Every lawn in the city has an edge of stone, a clipped hedge along its long sides and flowers in drifts of one color beside its path.
Hedges, beds and grass never stop a car.
The leaves of a hedge reach across its edges, so it ends in twigs.
Sheets that cross are lit from the same side, or the plant looks like an open book.
Leaves let part of the pictures through at their edge, so plants end softly at any distance, and a sheet seen from its edge fades out.
Grass and bushes grow in patches on the slopes, along the pass, on empty lots and at the foot of trees, with bare soil between them.
The ground below them is lush in one place and dry a few steps further.
A boulder is a block with worn edges, and moss covers what faces up.
Hills carry ridges and gullies, rock where they are steep, grass where they are not, and firs up to an uneven line below the crest.
Haze takes the contrast and then the color of whatever is far away.
Never move the ground, a trunk or a wall under the wheels for the sake of the picture.

## Delivery criteria

Drive the same vehicles through the same road network on both quality levels.
Core targets 30 FPS on an 8 GB Apple M3 and High targets 60 FPS on a 48 GB M5 Pro.
Protect steering response, tire behavior, brake lamps, road legibility, signals and collision before increasing visual resolution.
Log measured results with the exact hardware, build, scene and renderer.
A scenario check in a development tool cannot certify the performance of an Unreal package.

See [research](../research/README.md) for sources, alternatives and license boundaries.

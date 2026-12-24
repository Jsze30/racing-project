# Nightspan

These are the design plans for Port Sable.
The [player guide](../../README.md) covers the current build, controls and Mac setup.

The drive starts on the west quay of Port Sable, a fictional Pacific harbor after the rain.
A driver should be able to spot a landmark from a bridge, find a way to it without opening a map and discover a better road back.
There is no race countdown, objective feed or mandatory route.
The player owns a set of six vehicles from the first minute.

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
|---|---|---|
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

All designs, markings and vehicle names are original.
Use distinct body proportions, light signatures, weight, steering and drivetrains.
The driver's view behind each vehicle gets as much attention as the front.

| Key | Vehicle | Kind | Length / width / height | Wheelbase / track | Character |
|---|---|---|---|---|---|
| 1 | Kestrel R | Mid-engine coupe | 4.48 / 1.96 / 1.17 | 2.60 / 1.60 | Vermilion wedge, naturally aspirated, rear drive, rear buttresses |
| 2 | Alba GT | Electric touring fastback | 4.86 / 1.99 / 1.36 | 3.02 / 1.67 | Pearl, graphite roof, strong regenerative braking and all-wheel drive |
| 3 | Vesper 12 | Hybrid hypercar | 4.59 / 2.01 / 1.15 | 2.72 / 1.66 | Deep teal, carbon canopy, active airbrake and high-speed aero |
| 4 | Halcyon | Future interceptor | 4.76 / 2.04 / 1.19 | 2.88 / 1.69 | Violet-black, electric torque vectoring, deployable stabilizers |
| 5 | Kite 900 | Supersport | 2.06 / 0.72 / 1.14 | 1.42 / 0 | Red and cream, inline-four, rider leans with the bike |
| 6 | Wraith | Future motorcycle | 2.27 / 0.79 / 1.08 | 1.63 / 0 | Warm titanium, electric, enclosed drive rings and cyan optics |

## How it runs

The primary host is an Unreal Engine 5 C++ game named Nightspan, with a minimal startup level, a game mode, a possessed pawn, a camera, a scene component and a canvas HUD.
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
A rider can lean into a corner and straighten out without fighting the bike at a stop.
The first grip test is a steering reversal across wet lane markings, then a descent into a downhill braking zone.

## Visual standard

Use the rain as a surface treatment.
Wet roads need uneven reflection, patched tar, recognizable markings, gutters and metal covers.
The road should stay darker than the signs.
Keep the scene readable with practical street lamps, lit windows, taxi lamps and headlights.
The brightest lights should have visible sources and reflected color.
Large cool shapes and warm foreground detail carry the view when signs are off screen.
Keep HUD elements sparse and crisp, with no gradients, pills, decorative numbering or unnecessary prompts.

## Delivery criteria

Drive the same vehicles through the same road network on both quality levels.
The first target is 30 FPS on an 8 GB Apple M3, the second 60 FPS on a 48 GB M5 Pro.
Protect steering response, tire behavior, brake lamps, road legibility, signals and collision before increasing visual resolution.
Log measured results with the exact hardware, build, scene and renderer.
A scenario check in a development tool cannot certify the performance of an Unreal package.

See [research](../research/README.md) for sources, alternatives and license boundaries.

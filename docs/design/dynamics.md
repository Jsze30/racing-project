# Driving dynamics

Use the [garage](README.md#garage) for wheelbase L, track t and body dimensions, including the revised bike proportions.
Keep one rigid body per player vehicle in the portable C++20 library so playback and Unreal integrate identical forces at 120 Hz.
Consume [normalized inputs](../research/inputs.md#driving) once per step, sample contacts, compute loads, allocate torque, solve wheel forces, then advance body velocity before pose.
Use meters, kilograms, seconds, radians and g = 9.81 m/s² internally, with body X forward, Y right, Z up and positive yaw right.

## Vehicle parameters

These are original starting values for the shared vehicle definitions, including an occupant of 80 kg and [rolling radii](../research/vehicles.md#proposed-dimensions) shared with the meshes.
F is the static front weight fraction, h is center height, pairs are front/rear and the last two columns are effective drag and downforce areas.

| Vehicle | Mass kg | F | h m | Radius m | Ride Hz | Anti-roll kN/m | Dry μ | Peak slip ratio | Peak slip angle rad | CdA m² | ClA m² |
| --- | ---: | ---: | ---: | --- | --- | --- | ---: | ---: | --- | ---: | ---: |
| Kestrel R | 1500 | .46 | .50 | .335/.350 | 1.60/1.70 | 12/8 | 1.18 | .105 | .120/.130 | .63 | .16 |
| Alba GT | 2210 | .50 | .43 | .360/.360 | 1.32/1.43 | 13/7.5 | 1.09 | .115 | .135/.120 | .54 | .06 |
| Vesper 12 | 1630 | .43 | .44 | .345/.365 | 1.95/2.05 | 18/14 | 1.30 | .095 | .105/.110 | .68 | .94 |
| Halcyon | 1940 | .48 | .41 | .355/.355 | 1.75/1.85 | 16/13 | 1.19 | .100 | .110/.110 | .58 | .34 |
| Kite 900 | 278 | .52 | .58 | .300/.320 | 2.10/2.25 | 0/0 | 1.19 | .105 | .112/.125 | .34 | 0 |
| Wraith | 347 | .49 | .51 | .310/.330 | 1.85/2.00 | 0/0 | 1.15 | .110 | .125/.130 | .38 | 0 |

Place axles at X = (1−F)L and −FL relative to the mass center.
Initialize principal inertias as mass times squared radii of gyration, using (0.38 × width, 0.26 × length, 0.28 × length) for cars and (0.31 m, 0.35L, 0.33L) for bikes.
Apply drag opposite velocity at the mass center and downforce along local −Z at the axles, multiplying areas by 0.61 × forward speed squared and splitting downforce 42% forward.
Above 25 m/s with brake over 0.35, deploy Vesper's airbrake over 0.25 s for +0.48 m² drag and +0.32 m² rear downforce.
Extend Halcyon's stabilizers between 32 and 48 m/s with smoothstep for +0.46 m² rear downforce and +0.08 m² drag.
Expose both deployment fractions to presentation and retract the airbrake over 0.4 s below 20 m/s or 0.20 brake.

## Drive and shifts

Torque is total shaft torque before reduction, with electric outputs summed at equivalent shaft speed and Vesper's integrated motor upstream of the gearbox.
The last column gives maximum lift-off retardation in m/s² at closed throttle.

| Vehicle | Drive | Front share | Peak N·m | Peak or base / limit rpm | Forward ratios | Final reduction | Full torque rise s | Lift |
| --- | --- | ---: | ---: | --- | --- | ---: | ---: | ---: |
| Kestrel R | V8 | 0 | 510 | 6100 / 8600 | 3.20, 2.19, 1.64, 1.30, 1.07, .89 | 3.95 | .12 | .85 |
| Alba GT | Electric | .48 | 850 | 5400 / 17200 | 1 | 9.10 | .20 | 2.20 |
| Vesper 12 | V12 hybrid | .28 | 940 | 6500 / 9500 | 3.05, 2.14, 1.64, 1.33, 1.10, .93, .81 | 3.80 | .09 | 1.25 |
| Halcyon | Electric | .40 | 1080 | 6100 / 19400 | 1 | 8.25 | .13 | 1.65 |
| Kite 900 | Inline four | 0 | 190 | 10400 / 14500 | 2.62, 2.03, 1.67, 1.44, 1.29, 1.17 | 4.75 | .052 | 1.05 |
| Wraith | Electric | 0 | 440 | 5600 / 15800 | 1 | 7.20 | .05 | 1.40 |

Include Kite's primary reduction in the final factor and compute shaft rpm from mean driven wheel speed per axle weighted by drive share.
Interpolate the five torque samples from the vehicle catalog over normalized shaft speed.
While the clutch slips, raise the shaft speed from idle toward 46% of redline with throttle demand.
Use a driveline efficiency of 0.93 for performance cars and bikes except the Gold Wing Tour DCT, which uses 0.78.
Everyday cars use 0.81 for front drive, 0.80 for all-wheel drive and 0.82 for the single-motor EV.
A full pedal shifts a stepped gearbox up at 96% of redline.
At light load, shift earlier for quiet cruising and change down for passing when there is room below the rev ceiling.
The Civic, Vale and Alder adjust a continuous ratio between their lowest and tallest reductions.
Let engine speed rise by up to 28% of redline per second on a passing request, or 31% on the Vale.
For everyday cars, taper engine torque over the last 0.22 m/s before the rated top speed so drag does not cut the run short.
Use the same taper in the race planner and the garage estimate.
Require the rpm guard on every downshift and hold gear during ABS intervention or driven wheelspin.
While a car leans on another one, shift by rpm alone and bring every driven wheel exactly to its slip peak instead of letting it spin on the spot.
Use the [direction interlock](driving.md#controls) below 0.5 m/s with brake held and throttle released.
Use the car's reverse gear, final drive, wheel radii and redline to estimate its mechanical limit unless a lower speed is specified.
These estimates describe the game and do not establish the real car's electronic limit.
The [GT-R](https://usa.nissannews.com/en-US/releases/release-7cbe21246a278271e35b71171c0103cc), [LFA](https://www.carmanualsonline.info/lexus-lfa-2012-technical-information-lexus-2012-lfa-inside-the-lfa/12), [911 GT3 RS](https://download.newsroom.porsche.com/dam/jcr%3A1d390f77-93c3-49c0-89c7-634f5f02b26a/S22_3515_en.pdf#page=2), [F40](https://manualzz.com/doc/55811640/ferrari-1992-f40--f40-technical-manual), [Aventador SVJ](https://wearemotordriven.com/auto-exotica/ae-inside-lane/lamborghini-aventador-svj-the-pinnacle-of-lamborghini-v12-super-sports-cars/) and [AMG ONE](https://media.mercedes-benz.com/en/article/f2612158-3abe-409c-8b75-6581489ee0f2) use their listed reverse reductions.
The [Ford GT](https://www.drom.ru/catalog/ford/gt/418170/) and [P1](https://www.4enthusiasts.com/1-car-specs-data/2015-mclaren-p1) reductions come from secondary sources.
The Stingray uses [2.63 in reverse](https://www.corvette-mag.com/issues/135/articles/two-clutches-no-waiting) and the [observed 31 mph ceiling](https://www.corvetteblogger.com/2020/03/30/video-the-stradman-tests-the-top-speed-of-the-2020-corvette-in-both-forward-and-reverse-gears/).
Use an estimated 23 mph when a performance car has no reverse data.
Use lower parking governors for everyday cars, ranging from 7 to 9 m/s.
Use 32 km/h for Alba and about 40 km/h for the other electric cars, informed by [two measured EVs](https://origin.carexpert.com.au/car-videos/watch/how-fast-can-an-ev-go-in-reverse-is-there-a-speed-limit-blKsqul2).
Give every motorcycle powered reverse, at 10 mph for combustion models and 15 mph for electric ones, because walking one back like a real rider takes too long.
On any bike the rider can shift weight over the fork or rear tire and adjust pitch in flight.

## Contact, pitch and roll

Sweep each suspension axis against resident roads, reject normals over 60° from road up and clear all contact forces on a miss.
For corner mass M from static load, use k = M(2πf)² and c = 2ζ√(kM).
Use compression and rebound damping ratios of 0.43 and 0.72 on performance cars, 0.46 and 0.78 on everyday cars, and 0.68 in both directions for bikes.
From static ride height, allow 90 mm of droop and 85 mm of bump on performance cars and 115 mm in both directions on everyday cars.
Bring in the progressive bump stops at 90 mm of compression on everyday cars and 65 mm on performance cars.
For each of the [26 motorcycles](../../Source/Nightspan/Drive/NSCatalog.cpp), split front and rear travel separately into 30% droop and 70% bump.
Use the last 20 mm of compression for the bump stop.
Reduce preload toward full extension to let the tire unload smoothly.
On the Speedway, once a wheel has used up its travel and the bump stop, let the frame carry the rest of the climb, without giving the tire more grip.
On any bank outside the city, count the height of the mass square to the road when the game takes away part of a car's tipping, so full steering lock cannot roll it over.
Carry 26% of longitudinal load transfer through the links on everyday cars and 5.5% to 20% on performance cars depending on front ride frequency.
Under braking use 6% on most bikes, 23% on the KTM 1290 Super Adventure S and 60% on the Gold Wing Tour DCT to limit dive.
Let weight shift freely up to 0.7 g, then taper the shift to keep at least 14% of the lighter wheel's static load on a steady, level run.
For grounded car pairs add `clamp(Kbar(xL−xR), −FzL, FzR)` to left load and subtract it from right load.
Apply each full patch force at its contact position and sum `τ = Σ(r × force)` about the mass center.
Advance body angular velocity by `dt I⁻¹(τ − ω × Iω)`, then integrate and normalize orientation, with positive X rotation rolling left and positive Y pitching nose down.
Use [load transfer](../research/handling.md#suspension-and-load-transfer) only as a flat-road equilibrium check, with forward shift `m |ax| h/L` under braking and outward shift `m |ay| h/t` across both car axles.
At 0.8 g Kestrel should move 2.26 kN forward under braking or 3.68 kN outward in a steady turn, while Kite moves 0.78 kN forward at 0.7 g.

## Combined tire forces

Resolve road-relative patch velocity into steered forward u and right v and use `d = max(abs(u), 1)`, `κ = (Rωwheel−u)/d` and `α = atan2(v,d)`.
Set `p = (κ/κpeak, −α/αpeak + Cγ sin γ)` with rightward camber γ relative to the road, Cγ = 0 for cars and 0.65 for bikes.
For positive loads use `μ = μdry × surface × clamp((Fz/Mg)^−0.16, 0.75, 1.25)` with dry 1, wet asphalt 0.80, wet paint 0.63 and wet steel 0.54.
For q = length(p), return zero shear at zero demand, otherwise `(Fx,Fy) = μ Fz (p/q) G(q)`.
Use `G(q) = q(2−q)` up to unity and `0.88 + 0.12 exp(−(q−1)²)` thereafter so a slide retains steering authority.
Solve `Iwheel Δω/dt = Tdrive − Tbrake − R Fx(ωnew)` implicitly with signed braking limited at lock, using 1.5 kg·m² per car wheel and 0.60 kg·m² per bike wheel.
Below 1 m/s blend toward a rolling constraint within the combined μ Fz dt budget, except on wheels allowed to spin during a burnout or launch.
With the throttle released, let the brakes stop the wheels and hold the vehicle only within the available brake force and tire grip.

Slow wheels on a raised curb, on the walk and up to 1.85 m of paving behind it with 0.026 g for each m/s of speed, up to 60 m/s.
Let the car pass on at most 1.9 g of its drive there at 4 m/s and only 0.2 g from 40 m/s on, so with all wheels up every car settles near 60 mph.
Nitro keeps only a fifth of its push there, or it would carry a car along the walk at 90 mph and more.
Scale both with the share of wheels that stand there, and let all wheels carry them together, so the car never pulls to one side.
Let grass cost far less: 0.06 g plus 0.0024 g for each m/s, 0.15 g at 80 mph, with all of the engine and the nitro.
Gravel holds a wheel with 0.30 g.
Leave gutters, painted track kerbs, stunt parks and the airfield as they are, and let whoever turns into a driveway cross the walk for free.
Let a prop that breaks loose take speed by its weight, and let a light one drag along as if it weighed about 36 kg.
At 80 mph a cone then costs a car about 2 mph, a sign 3 and a street lamp 8.

## Steering and assists

Keep 100 at the center of the saved handling controls.
At that setting use drive and brake gains of 1.4 and 1.5 on cars and bikes in drive.
The brake gain sets the base pressure before speed assistance.
For cars in drive, multiply brake input by a factor that rises from 0.8 at first contact to 1 at full travel.
On bikes, increase brake gain by up to 15% as speed rises from 4.4 to 9 m/s.
Match the throttle and brake response of class D to the other cars on both keys and triggers.
In reverse keep the gentler pedal response and 1.0 drive and brake gains for class D.
Class D has no launch boost, burnout or nitro.
Use the same [cornering function](../../Source/Nightspan/Drive/NSDynamics.cpp) for the tires and the computer driver's estimate.
For all cars in drive, blend the parking factor of 0.90 into a road factor that goes from 2.54 to 2.43 between 14 and 36 m/s.
Divide this by the square root of the ratio of loaded to static weight so the benefit of each car's own downforce grows progressively.
Bring the grip factor up to at least 2.4 with the handbrake fully applied in drive, and in reverse on performance cars.
In stunt parks, give the short approaches to the walled tracks their original drive gain and the tracks extra surface grip.
Keep tire grip and stability assist at the driver's chosen settings.
Below 30 m/s shorten the car's yaw radius of gyration toward 0.21 × length at 8 m/s, so the nose turns in at once in town.
Between 10 and 30 m/s, reduce the rear tires' peak slip angle and increase yaw damping to keep small corrections predictable.
Give cars up to 42° of steering lock for parking and 34° at speed.
When rolling forward off the gas, add up to 9° of lock and fade it out between 6 and 16 m/s.
Set the turn radius from speed, tire grip and road bank, then steer the inside front wheel more than the outside one.
At speed, let cars turn tighter on a bank when `bankedGrip` allows it.
When tire grip limits the turn, full steering asks for 1.18 times the estimated sustainable curvature up to 14 m/s, toward 1.32 times at 27 m/s (60 mph) and back to 1.02 times from 45 m/s (100 mph) on.
So on a fast road full steering is the tightest line, and too much speed is what spoils it.
A tap makes a small correction and a held key brings the front tires up to peak grip.
Under power, compensate for the load leaving the front axle when steering, while keeping the tires' straight-line grip unchanged.
When the front tires run wide, keep limiting torque according to the turn requested so a drop in yaw rate cannot make the problem worse.
When a car coasts, blend in up to 28% more lateral grip over 0.3 seconds and ease it back out on the gas.
Reduce that extra margin under braking as the tires take on the work of slowing the car.
To keep the rear planted as the weight moves forward, give the rear tires up to 14% more lateral grip between 15 and 33 m/s while preserving their longitudinal grip.
Under light braking, add up to 15 percentage points on taller everyday cars, based on the height of the center of gravity relative to the wheelbase.
Fade it out in a slide, in reverse, or as the brake pedal goes from half to full travel.
When coasting around a bend, take up to 40% off engine braking and limit the speed lost to lateral tire scrub to .08 g at full assistance.
Fade that out between 27 and 36 m/s, when the rear slides or as either pedal is pressed.
When a car brakes in a turn, keep up to 85% of the front tires' grip for the turn that the driver asks for, less in a slide.
Fade that out from 31 to 44.7 m/s (70 to 100 mph), and leave straight braking alone.
When braking lightly into a turn, apply the extra braking assistance through the center of mass so it does not pull the front wheels out of the turn.
Between 27 and 45 m/s reduce the steering demand under full braking to 70% as the front tires have less grip left to turn.
Let the weight of a car follow the steering, at 2 per second into a bend and 0.7 per second out of it.
Full steering thrown the other way while the car still leans hard takes up to 70% of the rear tires' grip for a moment, so the tail swings out about 20° unless the driver catches it.
Turning in from straight ahead, a quick dodge and steering into a slide never do that.
Fade the swing out from 65 to 80 m/s, because no road is wide enough for it there.
From 45% of their peak slip on, let the front tires sing and the controller hum, so the driver hears and feels how much is left.

At a given speed, the same steering input requests the same curvature in forward and reverse.
Steering right in reverse swings the car's nose left, and stability assist helps it straighten as the wheel centers.

[Understeer](https://www.toyota.com.au/gazoo-racing/journal/track-sessions-understeer) lets a car run wider as front slip grows past the peak.
Cap the requested turn rate at the estimated grip limit.
Limit the front slip target to the angle of peak grip, including the correction for yaw rate.
Beyond that angle the tires scrub and the car can turn less even as the driver steers more.
Between 19 and 42 m/s, progressively reserve rear cornering force by comparing the loaded axles and their lever arms.
As front slip rises from 60% to 100% of its peak, reduce front lateral force by up to 28% to keep the rear planted, especially under power.
Easing off the steering restores grip as the front tires roll back toward their peak.
The handbrake and its release still allow the rear axle to slide and recover.
Reduce rear grip over time when a rider keeps steering into a slide or a fast car snaps out of a hard bend.

Multiply available wheel torque by front share for the front axle and its complement for the rear, splitting each axle equally between its driven wheels before assist corrections.
Split service demand `1.2 mg × brake` by measured front and rear normal loads, then by wheel load within each axle, skipping unloaded wheels.
At speed, let the part of a car's braking that the game adds act at its mass center along its course, as it does for bikes.
At the wheels it would turn every ripple, bent wheel or patch of poor grip into a twist, which made cars wobble under braking at 200 mph.
Blend lift-off linearly to zero by 15% throttle and below 2 m/s, and fade it out in proportion to brake pressure so the first touch of the pedal still slows the car.
Give performance tires 1.08 times their dry μ along the tread, and another 1.11 under drive.
For everyday cars, set longitudinal grip from each model's braking distance and lateral grip from its skidpad result before applying the shared assists.
Give motorcycle tires 1.12 times their μ under drive before tire warming.
Let rear grip build as weight moves back during launch.
On a normal launch from 1 to 9 m/s, target peak grip with enough torque left to accelerate the wheels and drivetrain.
On fast models, a rapid pull from idle to full throttle on a trigger or transmitter stick briefly allows extra wheel slip in first gear.
For a burnout near a stop, hold first gear, bias torque toward the primary drive axle and ease its brakes while both pedals are held.
Keep the vehicle still only if the other axle has enough brake force and grip left to resist the drive and the slope.
During a chirp or burnout, limit drive torque each step to what the wheel needs to reach the allowed tread speed.
Apply lift only to driven axles and replace up to the listed lift amount of service braking there with regeneration on electric and hybrid drives.
Limit drive and braking at each wheel using the larger of its previous lateral demand and the grip reserved for cornering.
Reduce the remaining drive and braking by up to another 8% as a bike leans.
Above 2 m/s cut individual brake or drive gain by 0.12 per step beyond peak braking or driving slip respectively and restore 0.025 per step below 80% of peak.
Reduce regeneration with ABS.
Light the brake lamps for the brake or the handbrake only, never for lifting off.
For Halcyon shift up to 15% of rear axle drive torque to the outside wheel in proportion to yaw rate deficit reaching 0.3 rad/s, respecting both tire limits.

Use the handbrake or bike rear brake to start a deliberate slide by locking the rear wheels.
With the brake held, steering into the bend on the keyboard swings the rear farther out.
Release the steering key to hold the angle or press the opposite key to bring the rear back in.
With a stick or phone tilt, set the angle directly until near full travel, where the rear can swing farther out.
The rear swings faster in the wet, and too much angle can spin a car or tip a bike.
On release under power, turn the path toward the nose at up to `min(2.4 × speed, 52)` m/s² in town and little more than the grip from 40 m/s on.
When a car slides forward under nitro, rotate its horizontal velocity toward the nose after updating yaw.
Scale the correction with thrust, preserve speed and leave some sideslip.
Fade the pull near a spin and stop it when the driver releases nitro or applies the service brake.

## Assisted rider

Use half each tire's width for its rounded shoulder radius and move the contact patch with [bike lean](../research/bikes.md#steering-and-balance).
At walking speed turn the fork directly while the rider keeps the bike upright.
At speed, a right input makes the rider briefly turn the fork left to lean the bike right, then steer right to hold the turn.
Limit lean by tire grip and each bike's ground clearance.
The Kite 900 can lean to 55° and the Gold Wing Tour DCT to 39°.
Keep short steering taps precise and respond faster when the rider holds or releases a key.
From 3.1 to 7.5 m/s, increase the rider's lean response to 1.5 times its base rate.
Use each bike's roll rate limit for both the player and visible rivals.
From 20 to 65 m/s, gradually reduce that limit by 18%.
Use the same cornering limit for steering and for rivals planning their turns.
As the bike leans, reserve grip on both tires for turning before applying drive, regeneration or the linked brakes.
If the rear slips, ease the drive further until the wheel tracks again.

Throw the rider off once a crash takes more than 19.4 m/s, scaled by the square root of Crash damage, or once a drift has brought the tail so far round that the motorcycle lies on its side.
From about there a car that hits the same barricade in the same way loses steering and power too.
Let the rider catch everything short of that at 68° of lean, 48° of pitch and 1.2 rad between nose and path, and change nothing below these limits.
Let a breakaway prop take only as much speed from a motorcycle as from a car of 1500 kg, or every street lamp is a wall.
Without a rider it tumbles until somebody gets back on, and it never stands up by itself.
Move the rider as 15 joints with the weight of a body, bones of fixed length, joints that only bend as far as real ones and leather that grips the road with 0.66.
Let muscles pull toward a pose without any force from outside: arms that circle in the air, hands between the head and the ground from 0.55 s before it, tucked in at speed, spread out while sliding, then loose.
The people on the walks fall with the same body, see [People and vehicles](streets.md#people-and-vehicles).
Put the rider back in the saddle 0.6 s after coming to rest and at most 3 s after the throw.
In an event wait 0.3 s and at most 1.6 s, and give back the speed that the same crash would have left a car by then: what the motorcycle still has and 9 m/s for each second, up to 35 m/s in a race and 20 m/s in a Chase.
Let a smaller hit bend the rider's upper body by up to 26° on a spring, and put a foot down below 0.5 m/s until the motorcycle passes 1.2 m/s, both only as a picture that moves no motorcycle.
Interpolate fork travel, wheels, bars and body pose from the same snapshots so wet-line reversals pass through neutral and downhill braking shows nose dive before camera recovery.

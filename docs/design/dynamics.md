# Driving dynamics

Use the [garage](README.md#garage) for wheelbase L, track t and body dimensions, including the revised bike proportions.
Keep one rigid body per player vehicle in the portable C++20 library so playback and Unreal integrate identical forces at 120 Hz.
Consume [normalized inputs](../research/inputs.md#driving) once per step, sample contacts, compute loads, allocate torque, solve wheel forces, then advance body velocity before pose.
Use meters, kilograms, seconds, radians and g = 9.81 m/s² internally, with body X forward, Y right, Z up and positive yaw right.

## Vehicle parameters

These are original starting values for the shared vehicle definitions, including an occupant of 80 kg and [rolling radii](../research/vehicles.md#proposed-dimensions) shared with the meshes.
F is the static front weight fraction, h is center height, pairs are front/rear and the last two columns are effective drag and downforce areas.

| Vehicle | Mass kg | F | h m | Radius m | Ride Hz | Anti-roll kN/m | Dry μ | Peak slip ratio | Peak slip angle rad | CdA m² | ClA m² |
|---|---:|---:|---:|---|---|---|---:|---:|---|---:|---:|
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
|---|---|---:|---:|---|---|---:|---:|---:|
| Kestrel R | V8 | 0 | 510 | 6100 / 8600 | 3.20, 2.19, 1.64, 1.30, 1.07, .89 | 3.95 | .12 | .85 |
| Alba GT | Electric | .48 | 850 | 5400 / 17200 | 1 | 9.10 | .20 | 2.20 |
| Vesper 12 | V12 hybrid | .28 | 940 | 6500 / 9500 | 3.05, 2.14, 1.64, 1.33, 1.10, .93, .81 | 3.80 | .09 | 1.25 |
| Halcyon | Electric | .40 | 1080 | 6100 / 19400 | 1 | 8.25 | .13 | 1.65 |
| Kite 900 | Inline four | 0 | 108 | 10400 / 14500 | 2.62, 2.03, 1.67, 1.44, 1.29, 1.17 | 4.75 | .10 | 1.05 |
| Wraith | Electric | 0 | 250 | 5600 / 15800 | 1 | 7.20 | .18 | 1.40 |

Include Kite's primary reduction in the final factor and compute shaft rpm from mean driven wheel speed per axle weighted by drive share.
For combustion and hybrid drives interpolate torque fractions 0.55, 0.82, 1.00 and 0.86 at idle, half peak rpm, peak rpm and limit, with idle at 1100 rpm for cars and 1600 for Kite.
Slip the launch clutch below idle, sampling at idle and transmitting the ramped throttle demand even at zero road speed.
Hold electric torque to base rpm then scale by base rpm divided by current rpm.
Multiply by throttle, both ratios and 0.93 efficiency, slew to demand over the listed rise time, cut on overrun at the limit and resume below 97%.
Upshift at 96% of limit in 75 ms (45 ms on Kite), keeping 70% of the torque through two clutches or none on SVJ and the sport bikes, holding the new gear for at least 0.35 s.
Downshift below 48% of limit or above 70% throttle if the lower gear yields at least 10% more wheel torque and stays below 90% of limit.
Require the rpm guard on every downshift and hold gear during ABS intervention or driven wheelspin.
While a car leans on another one, shift by rpm alone and bring every driven wheel exactly to its slip peak instead of letting it spin on the spot.
Use the [direction interlock](driving.md#controls) below 0.5 m/s with brake held and throttle released.
Use the car's reverse gear, final drive, wheel radii and redline to estimate its mechanical limit unless a lower speed is specified.
These estimates describe the game and do not establish the real car's electronic limit.
The [GT-R](https://usa.nissannews.com/en-US/releases/release-7cbe21246a278271e35b71171c0103cc), [LFA](https://www.carmanualsonline.info/lexus-lfa-2012-technical-information-lexus-2012-lfa-inside-the-lfa/12), [911 GT3 RS](https://download.newsroom.porsche.com/dam/jcr%3A1d390f77-93c3-49c0-89c7-634f5f02b26a/S22_3515_en.pdf#page=2), [F40](https://manualzz.com/doc/55811640/ferrari-1992-f40--f40-technical-manual), [Aventador SVJ](https://wearemotordriven.com/auto-exotica/ae-inside-lane/lamborghini-aventador-svj-the-pinnacle-of-lamborghini-v12-super-sports-cars/) and [AMG ONE](https://media.mercedes-benz.com/en/article/f2612158-3abe-409c-8b75-6581489ee0f2) use their listed reverse reductions.
The [Ford GT](https://www.drom.ru/catalog/ford/gt/418170/) and [P1](https://www.4enthusiasts.com/1-car-specs-data/2015-mclaren-p1) reductions come from secondary sources.
The Stingray uses [2.63 in reverse](https://www.corvette-mag.com/issues/135/articles/two-clutches-no-waiting) and the [observed 31 mph ceiling](https://www.corvetteblogger.com/2020/03/30/video-the-stradman-tests-the-top-speed-of-the-2020-corvette-in-both-forward-and-reverse-gears/).
Use an estimated 23 mph when a combustion car has no reverse data.
Use 32 km/h for Alba and about 40 km/h for the other electric cars, informed by [two measured EVs](https://origin.carexpert.com.au/car-videos/watch/how-fast-can-an-ev-go-in-reverse-is-there-a-speed-limit-blKsqul2).
The [Gold Wing's Walking Mode](https://hondanews.com/en-US/powersports/releases/release-17db0ac392e05757a316a01194020fc4-2024-honda-gold-wing-features-benefits) backs up at 1.2 km/h.
Estimate 2.8 km/h on the Ego+ from the [earlier Ego](https://asset.moto.it/pricelist/moto/9b9bcbb9e76d162330960794f468d8c3/web-catalogo-ego-2017.pdf#page=12).
Model other real motorcycles as being walked back at up to 1 m/s.
Nightspan's fictional bikes have powered reverse at 10 mph for combustion models and 15 mph for electric ones.
On any bike the rider can shift weight over the fork or rear tire and adjust pitch in flight.

## Contact, pitch and roll

Sweep each suspension axis against resident roads, reject normals over 60° from road up and clear all contact forces on a miss.
For corner mass M from static load, use k = M(2πf)² and c = 2ζ√(kM) with ζ = 0.44 in bump and 0.70 in rebound for cars and 0.68 for bikes.
Measure compression x from full extension, set static compression x₀ = 0.090 m for cars or 0.037 m for bikes and allow another 0.085 m of bump travel.
Compute normal load as `max(0, Mg + k(x−x₀) + c ẋ + 4k b²/0.020)` with b = clamp(x−x₀−0.065, 0, 0.034) for cars and at most 0.020 for bikes, deriving compression speed from relative patch velocity.
On the Speedway, once a wheel has used up its travel and the bump stop, let the frame carry the rest of the climb, without giving the tire more grip.
On any bank outside the city, count the height of the mass square to the road when the game takes away part of a car's tipping, so full steering lock cannot roll it over.
Carry 30% of longitudinal load transfer through the links instead of the springs, but only 6% on a braking bike so its fork dives.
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
Below 1 m/s blend toward a rolling constraint at zero speed, solving for impulses that cancel lateral and rolling slip within a combined μ Fz dt budget.
With brakes held constrain wheel spin to zero within brake torque capacity so a stopped vehicle can hold a grade.

## Steering and assists

At 100 the settings give the car described here twice the drive, about three times the braking and 2.3 times the cornering grip, so it answers at once and stays easy to place at its real weight.
Pick these for fun rather than realism, by driving the same courses with a simulated person on on/off keys and with one tilting a phone.
Below 30 m/s shorten the car's yaw radius of gyration toward 0.21 × length at 8 m/s, so the nose turns in at once in town.
Above 10 m/s halve the rear tires' peak slip angle and double the steering's yaw damping by 30 m/s, so a full key does not swing the nose far past the bend.
Scale car steering input by a center wheel angle of `atan(L × 10/max(speed²,1)) + 0.055` radians capped at 34°, then derive inner and outer angles from turn radius and half track.
Above town speed step the requested yaw rate at most `0.036 (1500/m)^0.7 (1 + 3(0.47−F))` rad/s beyond the one the tires already carry, so heavy cars answer later than light mid-engine ones.
Limit center wheel motion to 180°/s below 10 m/s, falling linearly to 60°/s at 40 m/s.
Multiply available wheel torque by front share for the front axle and its complement for the rear, splitting each axle equally between its driven wheels before assist corrections.
Split service demand `1.2 mg × brake` by measured front and rear normal loads, then by wheel load within each axle, skipping unloaded wheels.
Blend lift-off linearly to zero by 15% throttle and below 2 m/s, and fade it out in proportion to brake pressure so the first touch of the pedal still slows the car.
Give car tires 1.08 times their dry μ along the tread, and another 1.11 under drive.
Give motorcycle tires 2.3 times their μ under drive, so that they get away before any car.
Let the driven tires chirp up to 1 m/s, then hold them at peak slip until 9 m/s with torque to spare for the engine's own inertia.
Apply lift only to driven axles and replace up to the listed lift amount of service braking there with regeneration on electric and hybrid drives.
Limit each wheel's longitudinal demand to `sqrt(max(0,(μ Fz)²−Fy²))` using previous lateral force, reserving a further 8% on leaned bikes.
Above 2 m/s cut individual brake or drive gain by 0.12 per step beyond peak braking or driving slip respectively and restore 0.025 per step below 80% of peak.
Reduce regeneration with ABS.
Light the brake lamps for the brake or the handbrake only, never for lifting off.
On handbrake input cut rear drive and request rear brake torque of 1.4 × static rear load × rear radius, bypassing rear ABS and the longitudinal demand cap.
With the tail more than 6° out and power on, spin the locked rear tires faster than the road instead, so they push across the path with `1.5 sin²(tail)` of their grip and stop dragging.
While the handbrake is held, let steering into the turn swing the tail out at 1.6 rad/s, slowing to 0.95 at 50°, hold the angle without steering and bring it back at up to 2.5 rad/s against it.
Past about 75° nothing holds a car any more and it spins right round, while a motorcycle goes down past about 60°.
Let a stick or a tilted phone set the angle itself, 1.05 rad at full travel for cars and 0.8 for motorcycles, and flare out only past 85%.
On release turn the path toward the nose at up to `min(2.4 × speed, 52)` m/s² until the tires have bitten.
For Halcyon shift up to 15% of rear axle drive torque to the outside wheel in proportion to yaw rate deficit reaching 0.3 rad/s, respecting both tire limits.

## Assisted rider

Sweep rounded shoulders with 0.060/0.090 m front/rear section radii and move the patch with [bike lean](../research/bikes.md#steering-and-balance).
Below 2 m/s steer directly to 30° and stabilize rightward lean φ with `clamp(−Iroll(100φ + 16φ̇), ±0.65mgh)` in the rightward direction.
Fade balance torque and direct steering out with smoothstep from 2 to 7 m/s, disabling balance immediately on either lost contact and restoring over 0.2 s after landing.
Request `a = steer × g × min(tan(leanLimit), 0.9μ)` using the weaker contact and lean limits of 45° for Kite and 39° for Wraith.
Rate-limit target lean `atan(a/g)` to 112°/s on Kite and 102°/s on the others, scaled in from 10 to 28 m/s by `(260/m)^0.6` and a gyroscopic factor falling from 0.80 to 0.58 at 60 m/s, and blend toward `δ = atan(Lg tan φ/max(speed²,4)) − 0.14(target−φ) + 0.035φ̇` capped at ±12°.
A right input should briefly steer left, roll right and settle near 34° at 20 m/s on a level 60 m bend with sufficient grip.
Throw the rider off once a crash takes more than 19.4 m/s, scaled by the square root of Crash damage, or once a drift has brought the tail so far round that the motorcycle lies on its side.
From about there a car that hits the same barricade in the same way loses steering and power too.
Let the rider catch everything short of that at 68° of lean, 48° of pitch and 1.2 rad between nose and path, and change nothing below these limits.
Let a breakaway prop take only as much speed from a motorcycle as from a car of 1500 kg, or every street lamp is a wall.
Without a rider it tumbles until somebody gets back on, and it never stands up by itself.
Move the rider as 15 joints with the weight of a body, bones of fixed length, joints that only bend as far as real ones and leather that grips the road with 0.66.
Let muscles pull toward a pose without any force from outside: arms that circle in the air, hands between the head and the ground from 0.55 s before it, tucked in at speed, spread out while sliding, then loose.
Put the rider back in the saddle 0.6 s after coming to rest and at most 3 s after the throw.
In an event wait 0.3 s and at most 1.6 s, and give back the speed that the same crash would have left a car by then: what the motorcycle still has and 9 m/s for each second, up to 35 m/s in a race and 20 m/s in a Chase.
Let a smaller hit bend the rider's upper body by up to 26° on a spring, and put a foot down below 0.5 m/s until the motorcycle passes 1.2 m/s, both only as a picture that moves no motorcycle.
Interpolate fork travel, wheels, bars and body pose from the same snapshots so wet-line reversals pass through neutral and downhill braking shows nose dive before camera recovery.

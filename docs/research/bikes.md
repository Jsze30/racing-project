# Motorcycle handling

Build an assisted rider in C++ on one Chaos rigid body with combined bike and rider inertia, two sprung wheel contacts and independent wheel speeds.
Keep pitch and roll physical so the player can feel the front load up under braking and the steering get light on exit.
Use the same handling on both Macs and simplify distant traffic first.

## Steering and balance

Treat tuning values as starting points for playtesting.
Here `g` is gravity and `μ` is tire friction on the current surface.

- Below 2 m/s, steer directly up to 30° and use capped roll torque proportional to lean error minus roll rate damping.
  Aim upright at rest and progressively allow lean as speed rises, using [low-speed rider measurements](https://www.mdpi.com/2076-3417/9/11/2278) as guidance for feedback.
- Blend smoothly from direct steering to a signed lateral acceleration request between 2 and 7 m/s.
  On level ground, start with `a = stick × min(g × tan(42°), 0.9 × μ × g)` and target `atan(a/g)` from vertical.
  In a [steady turn](https://www.infrastructure.gov.au/sites/default/files/migrated/roads/safety/publications/1983/pdf/Mcycle_Skillspt1.pdf#page=79), 20 m/s around a 60 m radius gives roughly 34° of lean before tire width and rider offset.
- At speed, use [countersteering](https://www.ifz.de/wordpress/wp-content/uploads/2020/10/ifz_Forschungsheft_11.pdf#page=140) to initiate roll.
  For a left turn, briefly steer right until left roll develops, then unwind into the curve as roll rate predicts arrival at the target.
  Limit requested lean changes to 90°/s and reduce steering deflection with speed.
  For a first estimate of steady wheel angle, use `atan(wheelbase × a / speed²)` at riding speed and correct for measured roll error and roll rate.
- Fade the balance torque as steering takes over, disable it when either wheel loses load and ease it back after landing.
  Let contact forces turn the bike without directly setting yaw or snapping roll to the target.

## Grip and drive

- Sweep a rounded tread along each suspension axis so the [contact patch moves across the tire](https://www.research.unipd.it/handle/11577/2431262) as the bike leans.
  Measure camber against the local road normal, so a banked ramp changes tire forces even at the same world roll.
- Add lateral force from signed camber to the force opposing sideslip before limiting grip.
  [Padova tire measurements](https://www.research.unipd.it/handle/11577/2486330) show that camber thrust can exceed the sideslip contribution.
  Blend from damped contact slip velocity near rest to slip ratio and angle at speed to avoid division by near-zero speed.
- Apply each tire's forces at its patch with a shared limit `Fx² + Fy² ≤ (μ × Fz)²`, using actual suspension load for `Fz`.
  At 80% lateral utilization only 60% of peak force remains for braking or drive.
  Use [lean-aware braking and traction control](https://www.bosch-mobility.com/en/solutions/braking-systems/motorcycle-stability-control/) to trim torque before saturation and restore it progressively as the bike stands up.
- Drive the rear wheel through the torque curve, gearing and clutch, with engine braking on release.
  Start the sportbike with a 100 ms torque rise and a brief upshift cut, then give the heavier electric bike a continuous 180 ms ramp and rear regeneration limited by available grip.
- Bias linked brakes toward the loaded front wheel as the fork dives.
  For 270 kg combined mass, 0.58 m center height and 1.44 m wheelbase, steady 0.7 g braking shifts about 747 N forward on level pavement using [`ΔF = m × |a| × h / L`](https://e-university.tu-sofia.bg/e-publ/files/4379_Experimental%20study%20of%20motorcycle%20trim%20while%20brakin.pdf#page=2).
  Compare this with suspension loads without adding the transfer twice.

## Presentation and frame budget

Drive fork travel, swingarm, bars, wheel spin and hand placement from the simulation.
Keep the [rider more upright in tight slow turns](https://msf-usa.org/wp-content/uploads/2023/02/motorcycle-operator-manual.pdf#page=14), plant a boot at rest and lead fast turns with the helmet and inside shoulder.
Start chase camera roll at 15% of chassis lean, capped at 6°, with a level horizon option.

Recompute forces on [physics substeps](https://dev.epicgames.com/documentation/unreal-engine/physics-sub-stepping-in-unreal-engine) and interpolate the rendered pose.
Budget for a maximum step of 1/120 s, normally four steps at 30 FPS or two at 60 FPS, and profile on both Macs before committing to those targets.

## C++ references and reuse

- [Jolt controller](https://github.com/jrouwe/JoltPhysics/blob/f1b2b0a1291ab81529ebe2d1cb1e5783036a4475/Jolt/Physics/Vehicle/MotorcycleController.cpp#L99-L213) and [sample](https://github.com/jrouwe/JoltPhysics/blob/f1b2b0a1291ab81529ebe2d1cb1e5783036a4475/Samples/Tests/Vehicle/MotorcycleTest.cpp#L125-L131) illustrate filtered contact forces, grounded balance and rounded casts.
  Jolt steers directly and reacts to contact forces, so add deliberate countersteering in the rider model.
  [MIT](https://github.com/jrouwe/JoltPhysics/blob/f1b2b0a1291ab81529ebe2d1cb1e5783036a4475/LICENSE) requires retaining copyright and permission notices with copies or substantial portions.
- [Chrono Pac02](https://github.com/projectchrono/chrono/blob/7d1f3b56655bead20ecb038419b612a7103e0c8b/src/chrono_vehicle/wheeled_vehicle/tire/ChPac02Tire.cpp#L1800-L1890) illustrates low-speed blending and combined slip, but its [3° default camber limit](https://github.com/projectchrono/chrono/blob/7d1f3b56655bead20ecb038419b612a7103e0c8b/src/chrono_vehicle/wheeled_vehicle/tire/ChPac02Tire.cpp#L54) makes its defaults unsuitable for deep lean.
  [BSD-3-Clause](https://github.com/projectchrono/chrono/blob/7d1f3b56655bead20ecb038419b612a7103e0c8b/LICENSE) requires notices, conditions and disclaimer in source or binary distribution materials and restricts endorsement.

Use these ideas only and author the controller, tire curves, tuning, models and animations independently.
Keep third-party code, assets and published datasets out of the public repository.

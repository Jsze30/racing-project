# Night driving dynamics

Use one Chaos rigid body per playable vehicle and write the suspension, tire forces, wheel rotation and driver aids in portable C++ using SI units.
Let front grip fade gradually under heavy braking and return as the player eases off, so trail braking feels predictable.

## What to borrow

Study these ideas and independently implement the equations, curves and controls.
Keep vendor code, data files, artwork and engine source out of the public repository.

| C++ reference | Useful idea | Limitation |
| --- | --- | --- |
| Jolt [anti-roll bar](https://github.com/jrouwe/JoltPhysics/blob/f1b2b0a1291ab81529ebe2d1cb1e5783036a4475/Jolt/Physics/Vehicle/VehicleConstraint.cpp#L279-L299) and [motorcycle](https://github.com/jrouwe/JoltPhysics/blob/f1b2b0a1291ab81529ebe2d1cb1e5783036a4475/Jolt/Physics/Vehicle/MotorcycleController.cpp#L100-L112), [MIT](https://github.com/jrouwe/JoltPhysics/blob/f1b2b0a1291ab81529ebe2d1cb1e5783036a4475/LICENSE) | Pair wheel loads and use ground reactions to stabilize lean | Its controller depends on Jolt constraint impulses |
| Chrono [tire models](https://api.projectchrono.org/wheeled_tire.html) and [TMeasy implementation](https://github.com/projectchrono/chrono/blob/7d1f3b56655bead20ecb038419b612a7103e0c8b/src/chrono_vehicle/wheeled_vehicle/tire/ChTMeasyTire.cpp), [BSD-3-Clause](https://github.com/projectchrono/chrono/blob/7d1f3b56655bead20ecb038419b612a7103e0c8b/LICENSE) | Fiala couples slip with few parameters and TMeasy treats standstill separately | Fiala assumes zero camber, unsuitable for leaning bikes, and detailed Pacejka fits need tire data |
| PhysX [low-speed slip](https://github.com/NVIDIA-Omniverse/PhysX/blob/f87feb8a733d81fe168e427656bdcc11be104187/physx/source/physxvehicle/src/tire/VhTireFunctions.cpp#L116-L180), [Apache-2.0 for this subtree](https://github.com/NVIDIA-Omniverse/PhysX/blob/f87feb8a733d81fe168e427656bdcc11be104187/physx/LICENSE.md) | Bound slip denominators and use a separate static contact constraint | Increasing the denominator alone softens launches and cannot hold a slope |

## Starting scale

The [manual 718 Cayman](https://newsroom.porsche.com/dam/jcr%3A86a2a46d-fa29-42ef-8480-5d50a8d9974d/PCNA18_0111_us.pdf.PDF#page=17) weighs about 1,335 kg unladen with a 2.475 m wheelbase and 1.515/1.532 m tracks.
The [2020 Yamaha R1](https://cdn2.yamaha-motor.eu/prod/product-assets/2020/YZF1000R1/Factsheets/2020-YZF1000R1_en-GB.pdf#page=4) weighs 201 kg wet before the rider and has a 1.405 m wheelbase.
All tuning below is proposed, with an original 1,500 kg rear-drive coupe, 46% front load, 2.60 m wheelbase, 1.60 m tracks and 0.50 m center of mass height.

## Suspension and load transfer

- Sweep each wheel against drivable surfaces, reject wall normals and set all contact forces to zero in the air.
- For compression `x` from full spring extension, use `Fz = max(0, k x + c dx/dt + bumpStop)` along the road normal, with a progressive stop near full compression.
- Neglect unsprung vertical inertia and use [ride frequency](https://optimumg.com/wp-content/uploads/2020/01/SpringsDampers_Tech_Tip_1.pdf) `f`, corner mass `M`, wheel rate `k = M(2πf)²` and damping `c = 2ζ√(kM)`.
- At 1.60/1.70 Hz front/rear and `ζ = 0.55`, start at 34.9/46.2 kN/m and 3.82/4.76 kN·s/m per wheel, allowing 97/86 mm static sag.
- With both wheels grounded, add `Kbar(xL - xR)` to the left load and subtract it from the right, limiting the pair so neither goes negative.
- Start at 12/8 kN/m front/rear and shift [roll stiffness](https://www.racecar-engineering.com/articles/springs-and-dampers/) forward for gentler understeer or rearward for more rotation.

Apply the resultant at each contact patch so Chaos generates pitch and roll.
Use flat-road equilibrium only to interpret telemetry, since adding these [load transfers](https://upcommons.upc.edu/server/api/core/bitstreams/d57299c0-a31c-4818-8f68-0d2a7f87936f/content#page=27) again would double the effect.
At 0.8 g braking, `m |ax| h / wheelbase` shifts 2.26 kN rear to front, while a steady 0.8 g turn shifts `m |ay| h / track = 3.68 kN` from inside to outside across both axles.

## Shared grip

- Resolve chassis point velocity relative to the road into steered forward and lateral components `u,v` in m/s.
- With radius `R` and wheel speed `ω` in rad/s, use `d = max(|u|, 1 m/s)`, `κ = (Rω - u)/d` and `α = atan2(v,d)`.
- Form demand `p = (κ/0.10, -α/(0.12 rad))` and magnitude `q = length(p)`, returning zero tire shear at zero demand.
- For dry pavement start with `μ = 1.05 clamp((Fz/Fstatic)^(-0.10), 0.8, 1.2)` for positive loads, so doubling load gives less than twice the grip.
- Apply `(Fx,Fy) = μ Fz (p/q) G(q)` with `G = q(2-q)` through unity and `G = 0.88 + 0.12 exp(-(q-1)²)` beyond it for progressive breakaway.
- Solve `I dω/dt = Tdrive - Tbrake - R Fx` implicitly with signed braking torque limited at lockup, since explicit wheel updates can oscillate at low speed.
- Near rest blend into friction-limited rolling constraints, allowing locked wheels to hold a hill and releasing on drive torque.

Rate-limit steering with speed, trim drive torque near peak slip and let ABS release individual brakes before lockup.
Give an electric exotic a lower center of mass, greater yaw inertia and independent axle torque limits while keeping the same tire law.
For bikes include rider mass, rounded contact geometry and camber thrust within the same grip limit.
Use countersteering to approach `lean = atan(ay/g)` on level roads, with low-speed balance assistance and no aerial righting torque.

## UE5 integration

Target a 120 Hz [async fixed step](https://dev.epicgames.com/documentation/unreal-engine/physics-settings-in-the-unreal-engine-project-settings) and consume timestamped controls through a [Chaos simulation callback](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Chaos/ISimCallbackObject).
Keep road queries and force application in the UE adapter on the physics thread and interpolate snapshots for rendering.
At a centimeter-based solver boundary multiply meters and newtons by 100 and N·m by 10,000.
Epic marks async stepping experimental and [ordinary substepping](https://dev.epicgames.com/documentation/unreal-engine/physics-substepping-in-unreal-engine) can vary step length.
Profile the whole solver at four steps per 30 FPS frame on the 8 GB M3 and two per 60 FPS frame on the 48 GB M5 Pro before promising either target.
Use lane following for distant traffic and reduce active traffic physics first if the solver falls behind.

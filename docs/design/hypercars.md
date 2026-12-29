# Hypercars

## Performance targets

These are dry-road targets for the [vehicle catalog](../../Source/Nightspan/Drive/NSCatalog.cpp).
The simulation has its own tire, transmission and aerodynamic models, so measured times can differ.

| Garage | Drive | Peak power | Peak torque | Limit | 0-100 km/h | Top speed |
|---|---|---:|---:|---:|---:|---:|
| 7 · [McLaren P1](https://www.mclaren.com/cars/gl_en/ultimate-models/mclaren-p1) | Rear, hybrid V8 | 674 kW | 900 Nm | 8,500 rpm | 2.8 s | 350 km/h |
| 8 · [Porsche Mission S](https://newsroom.porsche.com/en_PAP/2026/products/porsche-mission-s-vision-model-43567.html) (estimates) | Rear | 551 kW | 680 Nm | 9,000 rpm | 3.2 s | 335 km/h |
| 9 · [Lamborghini Aventador SVJ](https://www.lamborghini.com/en-en/history/aventador-svj) | All four, V12 | 566 kW | 720 Nm | 8,700 rpm | 2.8 s | Over 350 km/h |

McLaren's [technical sheet](https://images-stag.jazelc.com/uploads/mclarenlongisland-m2e/P1_Technical_Specification.pdf) gives combined output and the engine limit.
The [P1 handbook, pages 7.5 to 7.7](https://manualzz.com/doc/62187473/mclaren-p1-owner-s-handbook-manual) supplies the acceleration target, seven ratios and 1,572 kg mass with an 80 kg driver.
The electric motor fills out the middle of the P1 torque curve.

Porsche describes a mid-engine concept in Firn White Metallic with design cues from the 911 GT1.
Its announcement gives no performance figures.
All Mission S dimensions, chassis settings, drive layout and performance values here are estimates for The Racing Project.

Lamborghini's [SVJ launch specifications](https://preview.thenewsmarket.com/Previews/lamb/DocumentAssets/518301.pdf) give the seven ratios, 43% front weight and 1,525 kg dry mass.
The game estimates 1,740 kg with fluids and driver and uses one final drive with a fixed 26.5% front torque share.

## Fit and handling

Dimensions are in millimeters except rim diameters in inches.
Pairs list front then rear.
The [physics model](dynamics.md) uses one track width for both axles and measures the driver's eye from the ground midway between them.

| Car | Length × width × height | Wheelbase | Track | Rolling radius | Tire width | Rim | Eye X, Y, Z |
|---|---|---:|---:|---:|---:|---:|---|
| P1 | 4588 × 1946 × 1188 | 2670 | 1610 | 327 / 349 | 245 / 315 | 19 / 20 | -55, -340, 998 |
| Mission S | 4650 × 2040 × 1185 | 2750 | 1674 | 351 / 367 | 275 / 325 | 20 / 21 | -25, -350, 995 |
| SVJ | 4943 × 2098 × 1136 | 2700 | 1720 | 338 / 353 | 255 / 355 | 20 / 21 | -40, -365, 946 |

The [cockpit camera](../../Source/Nightspan/Drive/NSCamera.cpp) can move 30 mm forward under braking and 20 mm sideways in a turn.
Each eye stays at least 110 mm below the modeled canopy through that travel.
The [instrument cluster](../../Source/Nightspan/Drive/NSCabin.cpp) sits 683 mm ahead and 257 mm below the resting eye, about 21 degrees below horizontal.

The five torque samples approximate each engine's power delivery.
The P1 and SVJ use their own curves to preserve peak torque and peak power within the available samples.
Their top gears allow more speed at redline than the engines can sustain against drag.
The P1's raised wing adds drag and rear load separately from the catalog values.

[DriveLab](../../Tools/DriveLab/main.cpp) measures the launch and stop on Kiln Coast Road from the 1,000 m mark with keyboard and analog controls.
Compare runs at the same road wetness and check the speed and gear readouts under braking in cockpit view.

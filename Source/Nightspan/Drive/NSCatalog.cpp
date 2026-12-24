#include "NSVehicle.h"

namespace night {

static constexpr float torqueFraction(const Spec& car, float rpm, float peakRpm) {
    if (car.electric)
        return rpm <= peakRpm ? 1.f : peakRpm / rpm;

    const float halfway = peakRpm * 0.5f;
    if (rpm <= car.idle)
        return 0.55f;
    if (rpm < halfway)
        return lerp(0.55f, 0.82f, (rpm - car.idle) / (halfway - car.idle));
    if (rpm < peakRpm)
        return lerp(0.82f, 1.f, (rpm - halfway) / halfway);
    return lerp(1.f, 0.86f, (rpm - peakRpm) / (car.redline - peakRpm));
}

static constexpr Spec drivetrain(Spec car) {
    // At zero slip, the shaft sees the drive-weighted angular speeds of both axles.
    float topGear = car.ratios.front();
    for (float ratio : car.ratios) {
        if (ratio == 0.f)
            break;
        topGear = ratio;
    }
    const float wheelRate = car.driveFront / car.frontRadius + (1.f - car.driveFront) / car.rearRadius;
    car.maxSpeed = car.redline * Tau / (60.f * topGear * car.finalDrive * wheelRate);

    // Nominal front share under 0.7 g braking on level ground.
    car.brakeBias = car.frontWeight + 0.7f * car.cg / car.wheelbase;
    return car;
}

static constexpr Spec drivetrain(Spec car, float peakNm, float peakRpm) {
    for (std::size_t i = 0; i < car.torque.size(); ++i) {
        const float rpm = car.redline * static_cast<float>(i) / (car.torque.size() - 1);
        car.torque[i] = peakNm * torqueFraction(car, rpm, peakRpm);
    }
    return drivetrain(car);
}

const Spec& spec(Model model) {
    static constexpr std::array garage{
        drivetrain({
            .model = Model::Kestrel, .name = "Kestrel R",
            .description = "The ferry apprentice's rear-drive V8 coupe",
            .color = 0xEE4326,
            .length = 4.48f, .width = 1.96f, .height = 1.17f, .wheelbase = 2.60f, .track = 1.60f,
            .frontRadius = 0.335f, .rearRadius = 0.350f,
            .mass = 1500, .frontWeight = 0.46f, .cg = 0.50f,
            .frontRide = 1.60f, .rearRide = 1.70f, .frontBar = 12000, .rearBar = 8000,
            .mu = 1.08f, .slipRatio = 0.105f, .frontSlip = 0.120f, .rearSlip = 0.130f,
            .drag = 0.63f, .downforce = 0.16f,
            .driveFront = 0.f, .finalDrive = 3.95f, .redline = 8600, .idle = 1100,
            .ratios = {3.20f, 2.19f, 1.64f, 1.30f, 1.07f, 0.89f},
            .eye = {-0.08f, -0.36f, 0.985f}
        }, 510, 6100),
        drivetrain({
            .model = Model::Alba, .name = "Alba GT",
            .description = "Saltglass Hotel's electric GT with lift-off braking",
            .color = 0xEDEBE2, .electric = true,
            .length = 4.86f, .width = 1.99f, .height = 1.36f, .wheelbase = 3.02f, .track = 1.67f,
            .frontRadius = 0.360f, .rearRadius = 0.360f,
            .mass = 2210, .frontWeight = 0.50f, .cg = 0.43f,
            .frontRide = 1.40f, .rearRide = 1.50f, .frontBar = 18000, .rearBar = 10000,
            .mu = 1.02f, .slipRatio = 0.115f, .frontSlip = 0.135f, .rearSlip = 0.120f,
            .drag = 0.54f, .downforce = 0.06f,
            .driveFront = 0.48f, .finalDrive = 9.10f, .redline = 17200, .idle = 0,
            .ratios = {1.f},
            .eye = {0.19f, -0.385f, 1.155f}
        }, 850, 5400),
        drivetrain({
            .model = Model::Vesper, .name = "Vesper 12",
            .description = "A bonded V12 hybrid with an active airbrake",
            .color = 0x08736F,
            .length = 4.59f, .width = 2.01f, .height = 1.15f, .wheelbase = 2.72f, .track = 1.66f,
            .frontRadius = 0.345f, .rearRadius = 0.365f,
            .mass = 1630, .frontWeight = 0.43f, .cg = 0.44f,
            .frontRide = 1.95f, .rearRide = 2.05f, .frontBar = 18000, .rearBar = 14000,
            .mu = 1.18f, .slipRatio = 0.095f, .frontSlip = 0.105f, .rearSlip = 0.110f,
            .drag = 0.68f, .downforce = 0.94f,
            .driveFront = 0.28f, .finalDrive = 3.80f, .redline = 9500, .idle = 1100,
            .ratios = {3.05f, 2.14f, 1.64f, 1.33f, 1.10f, 0.93f, 0.81f},
            .eye = {-0.035f, -0.335f, 0.955f}
        }, 940, 6500),
        drivetrain({
            .model = Model::Halcyon, .name = "Halcyon",
            .description = "Port test car with electric torque vectoring",
            .color = 0x382951, .electric = true,
            .length = 4.76f, .width = 2.04f, .height = 1.19f, .wheelbase = 2.88f, .track = 1.69f,
            .frontRadius = 0.355f, .rearRadius = 0.355f,
            .mass = 1940, .frontWeight = 0.48f, .cg = 0.41f,
            .frontRide = 1.75f, .rearRide = 1.85f, .frontBar = 16000, .rearBar = 13000,
            .mu = 1.12f, .slipRatio = 0.100f, .frontSlip = 0.110f, .rearSlip = 0.110f,
            .drag = 0.58f, .downforce = 0.34f,
            .driveFront = 0.40f, .finalDrive = 8.25f, .redline = 19400, .idle = 0,
            .ratios = {1.f},
            .eye = {0.065f, -0.325f, 1.005f}
        }, 1080, 6100),
        drivetrain({
            .model = Model::Kite, .name = "Kite 900",
            .description = "A night courier's high-revving inline four",
            .color = 0xD51D32, .bike = true,
            .length = 2.06f, .width = 0.72f, .height = 1.14f, .wheelbase = 1.42f, .track = 0.f,
            .frontRadius = 0.300f, .rearRadius = 0.320f,
            .mass = 278, .frontWeight = 0.52f, .cg = 0.58f,
            .frontRide = 2.10f, .rearRide = 2.25f, .frontBar = 0, .rearBar = 0,
            .mu = 1.13f, .slipRatio = 0.105f, .frontSlip = 0.112f, .rearSlip = 0.125f,
            .drag = 0.34f, .downforce = 0.f,
            .driveFront = 0.f, .finalDrive = 4.75f, .redline = 14500, .idle = 1600,
            .ratios = {2.62f, 2.03f, 1.67f, 1.44f, 1.29f, 1.17f},
            .eye = {0.115f, 0.f, 1.285f}
        }, 108, 10400),
        drivetrain({
            .model = Model::Wraith, .name = "Wraith",
            .description = "Helix lab bike with rear-wheel regeneration",
            .color = 0xB9A68C, .bike = true, .electric = true,
            .length = 2.27f, .width = 0.79f, .height = 1.08f, .wheelbase = 1.63f, .track = 0.f,
            .frontRadius = 0.310f, .rearRadius = 0.330f,
            .mass = 347, .frontWeight = 0.49f, .cg = 0.51f,
            .frontRide = 1.85f, .rearRide = 2.00f, .frontBar = 0, .rearBar = 0,
            .mu = 1.06f, .slipRatio = 0.110f, .frontSlip = 0.125f, .rearSlip = 0.130f,
            .drag = 0.38f, .downforce = 0.f,
            .driveFront = 0.f, .finalDrive = 7.20f, .redline = 15800, .idle = 0,
            .ratios = {1.f},
            .eye = {0.045f, 0.f, 1.305f}
        }, 250, 5600),
        drivetrain({
            .model = Model::P1, .name = "McLaren P1",
            .description = "Twin-turbo V8 hybrid",
            .color = 0xFF790E,
            .length = 4.588f, .width = 1.946f, .height = 1.188f, .wheelbase = 2.670f, .track = 1.610f,
            .frontRadius = 0.327f, .rearRadius = 0.349f,
            .mass = 1572, .frontWeight = 0.42f, .cg = 0.44f,
            .frontRide = 1.95f, .rearRide = 2.10f, .frontBar = 18000, .rearBar = 13000,
            .mu = 1.44f, .slipRatio = 0.095f, .frontSlip = 0.103f, .rearSlip = 0.112f,
            // The raised wing adds 0.061 m² of drag and 0.245 m² of downforce at speed.
            .drag = 0.883f, .downforce = 0.775f,
            .driveFront = 0.f, .finalDrive = 3.308f, .redline = 8500, .idle = 1100,
            .ratios = {3.981f, 2.613f, 1.905f, 1.479f, 1.161f, 0.906f, 0.686f},
            .torque = {450, 750, 900, 900, 757},
            .eye = {-0.055f, -0.340f, 0.998f}
        }),
        drivetrain({
            .model = Model::MissionS, .name = "Porsche Mission S",
            .description = "Mid-engine concept, GT1 roots",
            .color = 0xF3F5F4,
            .length = 4.650f, .width = 2.040f, .height = 1.185f, .wheelbase = 2.750f, .track = 1.674f,
            .frontRadius = 0.351f, .rearRadius = 0.367f,
            .mass = 1550, .frontWeight = 0.44f, .cg = 0.43f,
            .frontRide = 1.85f, .rearRide = 1.98f, .frontBar = 16000, .rearBar = 12500,
            .mu = 1.36f, .slipRatio = 0.098f, .frontSlip = 0.106f, .rearSlip = 0.110f,
            .drag = 0.82f, .downforce = 0.78f,
            .driveFront = 0.f, .finalDrive = 4.00f, .redline = 9000, .idle = 1100,
            .ratios = {3.45f, 2.41f, 1.83f, 1.48f, 1.24f, 1.06f, 0.91f},
            .eye = {-0.025f, -0.350f, 0.995f}
        }, 680, 6750),
        drivetrain({
            .model = Model::SVJ, .name = "Lamborghini Aventador SVJ",
            .description = "All-wheel drive, 6.5-liter V12",
            .color = 0x79D31D,
            .length = 4.943f, .width = 2.098f, .height = 1.136f, .wheelbase = 2.700f, .track = 1.720f,
            .frontRadius = 0.338f, .rearRadius = 0.353f,
            .mass = 1740, .frontWeight = 0.43f, .cg = 0.45f,
            .frontRide = 2.00f, .rearRide = 2.12f, .frontBar = 20500, .rearBar = 16000,
            .mu = 1.26f, .slipRatio = 0.093f, .frontSlip = 0.101f, .rearSlip = 0.106f,
            .drag = 0.86f, .downforce = 0.90f,
            .driveFront = 0.265f, .finalDrive = 3.273f, .redline = 8700, .idle = 1100,
            .ratios = {3.909f, 2.438f, 1.810f, 1.458f, 1.185f, 0.967f, 0.844f},
            .torque = {340, 525, 647, 720, 621},
            .eye = {-0.040f, -0.365f, 0.946f}
        })
    };
    static_assert(garage.size() == ModelCount);
    const auto index = static_cast<std::size_t>(model);
    return index < garage.size() ? garage[index] : garage.front();
}

} // namespace night

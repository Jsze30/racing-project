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
    if (car.maxSpeed <= 0.f) car.maxSpeed = car.redline * Tau / (60.f * topGear * car.finalDrive * wheelRate);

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
            .mu = 1.18f, .slipRatio = 0.105f, .frontSlip = 0.120f, .rearSlip = 0.130f,
            .drag = 0.63f, .downforce = 0.16f,
            .driveFront = 0.f, .finalDrive = 3.95f, .redline = 8600, .idle = 1100,
            .ratios = {3.20f, 2.19f, 1.64f, 1.30f, 1.07f, 0.89f},
            .eye = {-0.08f, -0.36f, 0.985f},
            .rise = 0.05f, .lift = 0.85f, .nose = 2.16f, .bumpers = {0.072f, -0.095f, 0.55f, 0.83f},
            .caliper = 0xf2ae2b, .head = {2.106f, 0.621f, 0.383f}, .stop = {-2.32f, 0.657f, 0.634f}, .registration = "WQ 814"
        }, 565, 6100),
        drivetrain({
            .model = Model::Alba, .name = "Alba GT",
            .description = "Saltglass Hotel's electric GT with lift-off braking",
            .color = 0xEDEBE2, .electric = true,
            .length = 4.86f, .width = 1.99f, .height = 1.36f, .wheelbase = 3.02f, .track = 1.67f,
            .frontRadius = 0.360f, .rearRadius = 0.360f,
            .mass = 2210, .frontWeight = 0.50f, .cg = 0.43f,
            .frontRide = 1.32f, .rearRide = 1.43f, .frontBar = 13000, .rearBar = 7500,
            .mu = 1.09f, .slipRatio = 0.115f, .frontSlip = 0.135f, .rearSlip = 0.120f,
            .drag = 0.54f, .downforce = 0.06f,
            .driveFront = 0.48f, .finalDrive = 9.10f, .redline = 17200, .idle = 0,
            .ratios = {1.f},
            .eye = {0.19f, -0.385f, 1.155f},
            .rise = 0.045f, .lift = 2.2f, .nose = 2.34f, .bumpers = {0.003f, -0.039f, 0.66f, 0.84f},
            .caliper = 0x477b95, .head = {2.353f, 0.734f, 0.575f}, .stop = {-2.45f, 0.684f, 0.719f}, .registration = "PS 02"
        }, 850, 5400),
        drivetrain({
            .model = Model::Vesper, .name = "Vesper 12",
            .description = "A bonded V12 hybrid with an active airbrake",
            .color = 0x08736F,
            .length = 4.59f, .width = 2.01f, .height = 1.15f, .wheelbase = 2.72f, .track = 1.66f,
            .frontRadius = 0.345f, .rearRadius = 0.365f,
            .mass = 1630, .frontWeight = 0.43f, .cg = 0.44f,
            .frontRide = 1.95f, .rearRide = 2.05f, .frontBar = 18000, .rearBar = 14000,
            .mu = 1.30f, .slipRatio = 0.095f, .frontSlip = 0.105f, .rearSlip = 0.110f,
            .drag = 0.68f, .downforce = 0.94f,
            .driveFront = 0.28f, .finalDrive = 3.80f, .redline = 9500, .idle = 1100,
            .ratios = {3.05f, 2.14f, 1.64f, 1.33f, 1.10f, 0.93f, 0.81f},
            .eye = {-0.035f, -0.335f, 0.955f},
            .rise = 0.042f, .lift = 1.25f, .nose = 2.38f, .bumpers = {-0.087f, 0.071f, 0.43f, 0.95f},
            .caliper = 0xe66832, .head = {2.188f, 0.652f, 0.458f}, .stop = {-2.206f, 0.756f, 0.613f}, .registration = "IM 512"
        }, 940, 6500),
        drivetrain({
            .model = Model::Halcyon, .name = "Halcyon",
            .description = "Port test car with electric torque vectoring",
            .color = 0x382951, .electric = true,
            .length = 4.76f, .width = 2.04f, .height = 1.19f, .wheelbase = 2.88f, .track = 1.69f,
            .frontRadius = 0.355f, .rearRadius = 0.355f,
            .mass = 1940, .frontWeight = 0.48f, .cg = 0.41f,
            .frontRide = 1.75f, .rearRide = 1.85f, .frontBar = 16000, .rearBar = 13000,
            .mu = 1.19f, .slipRatio = 0.100f, .frontSlip = 0.110f, .rearSlip = 0.110f,
            .drag = 0.58f, .downforce = 0.34f,
            .driveFront = 0.40f, .finalDrive = 8.25f, .redline = 19400, .idle = 0,
            .ratios = {1.f},
            .eye = {0.065f, -0.325f, 1.005f},
            .rise = 0.042f, .lift = 1.65f, .nose = 2.4f, .bumpers = {-0.031f, 0.002f, 0.61f, 0.71f},
            .caliper = 0xd28655, .head = {2.359f, 0.562f, 0.495f}, .stop = {-2.275f, 0.778f, 0.611f}, .registration = "PA 067"
        }, 1080, 6100),
        drivetrain({
            .model = Model::Kite, .name = "Kite 900",
            .description = "A night courier's high-revving inline four",
            .color = 0xD51D32, .bike = true,
            .length = 2.06f, .width = 0.72f, .height = 1.14f, .wheelbase = 1.42f, .track = 0.f,
            .frontRadius = 0.300f, .rearRadius = 0.320f,
            .mass = 278, .frontWeight = 0.52f, .cg = 0.58f,
            .frontRide = 2.10f, .rearRide = 2.25f, .frontBar = 0, .rearBar = 0,
            .mu = 1.19f, .slipRatio = 0.105f, .frontSlip = 0.112f, .rearSlip = 0.125f,
            .drag = 0.34f, .downforce = 0.f,
            .driveFront = 0.f, .finalDrive = 4.75f, .redline = 14500, .idle = 1600,
            .ratios = {2.62f, 2.03f, 1.67f, 1.44f, 1.29f, 1.17f},
            .eye = {0.115f, 0.f, 1.285f},
            .rise = 0.052f, .lift = 1.05f, .nose = 1.01f, .bumpers = {},
            .caliper = 0xbc8646, .head = {0.909f, 0.114f, 0.798f}, .stop = {-1.069f, 0.051f, 0.902f}, .registration = "NL 9"
        }, 190, 10400),
        drivetrain({
            .model = Model::Wraith, .name = "Wraith",
            .description = "Helix lab bike with rear-wheel regeneration",
            .color = 0xB9A68C, .bike = true, .electric = true,
            .length = 2.27f, .width = 0.79f, .height = 1.08f, .wheelbase = 1.63f, .track = 0.f,
            .frontRadius = 0.310f, .rearRadius = 0.330f,
            .mass = 347, .frontWeight = 0.49f, .cg = 0.51f,
            .frontRide = 1.85f, .rearRide = 2.00f, .frontBar = 0, .rearBar = 0,
            .mu = 1.15f, .slipRatio = 0.110f, .frontSlip = 0.125f, .rearSlip = 0.130f,
            .drag = 0.38f, .downforce = 0.f,
            .driveFront = 0.f, .finalDrive = 7.20f, .redline = 15800, .idle = 0,
            .ratios = {1.f},
            .eye = {0.045f, 0.f, 1.305f},
            .rise = 0.05f, .lift = 1.4f, .nose = 1.125f, .bumpers = {},
            .caliper = 0x686c73, .head = {0.96f, 0.026f, 0.783f}, .stop = {-1.095f, 0.f, 0.773f}, .registration = "HX 7"
        }, 440, 5600),
        drivetrain({
            .model = Model::P1, .name = "McLaren P1",
            .description = "Twin-turbo V8 hybrid",
            .color = 0xFF790E,
            .length = 4.588f, .width = 1.946f, .height = 1.188f, .wheelbase = 2.670f, .track = 1.610f,
            .frontRadius = 0.327f, .rearRadius = 0.349f,
            .mass = 1572, .frontWeight = 0.42f, .cg = 0.44f,
            .frontRide = 1.95f, .rearRide = 2.10f, .frontBar = 18000, .rearBar = 13000,
            .mu = 1.25f, .slipRatio = 0.095f, .frontSlip = 0.103f, .rearSlip = 0.112f,
            // The raised wing adds 0.061 m² of drag and 0.245 m² of downforce at speed.
            .drag = 0.883f, .downforce = 0.775f,
            .driveFront = 0.f, .finalDrive = 3.308f, .redline = 8500, .idle = 1100, .maxSpeed = 250.f * MetersPerMile / 3600.f,
            .ratios = {3.981f, 2.613f, 1.905f, 1.479f, 1.161f, 0.906f, 0.686f},
            .torque = {450, 750, 900, 900, 757},
            .eye = {-0.055f, -0.340f, 0.998f},
            .rise = 0.042f, .lift = 1.25f, .nose = 2.36f, .bumpers = {-0.042f, 0.028f, 0.45f, 0.85f},
            .caliper = 0xff6316, .head = {2.36f, 0.69f, 0.536f}, .stop = {-2.256f, 0.579f, 0.671f}, .registration = "MK 375"
        }),
        drivetrain({
            .model = Model::MissionS, .name = "Porsche Mission S",
            .description = "Mid-engine concept, GT1 roots",
            .color = 0xF3F5F4,
            .length = 4.650f, .width = 2.040f, .height = 1.185f, .wheelbase = 2.750f, .track = 1.674f,
            .frontRadius = 0.351f, .rearRadius = 0.367f,
            .mass = 1550, .frontWeight = 0.44f, .cg = 0.43f,
            .frontRide = 1.85f, .rearRide = 1.98f, .frontBar = 16000, .rearBar = 12500,
            .mu = 1.30f, .slipRatio = 0.098f, .frontSlip = 0.106f, .rearSlip = 0.110f,
            .drag = 0.82f, .downforce = 0.78f,
            .driveFront = 0.f, .finalDrive = 4.00f, .redline = 9000, .idle = 1100,
            .ratios = {3.45f, 2.41f, 1.83f, 1.48f, 1.24f, 1.06f, 0.91f},
            .eye = {-0.025f, -0.350f, 0.995f},
            .rise = 0.05f, .lift = 0.95f, .nose = 2.41f, .bumpers = {-0.057f, 0.051f, 0.43f, 0.84f},
            .caliper = 0xd4f22b, .head = {2.36f, 0.775f, 0.604f}, .stop = {-2.288f, 0.665f, 0.657f}, .registration = "MS 917"
        }, 680, 6750),
        drivetrain({
            .model = Model::SVJ, .name = "Lamborghini Aventador SVJ",
            .description = "All-wheel drive, 6.5-liter V12",
            .color = 0x79D31D,
            .length = 4.943f, .width = 2.098f, .height = 1.136f, .wheelbase = 2.700f, .track = 1.720f,
            .frontRadius = 0.338f, .rearRadius = 0.353f,
            .mass = 1740, .frontWeight = 0.43f, .cg = 0.45f,
            .frontRide = 2.00f, .rearRide = 2.12f, .frontBar = 20500, .rearBar = 16000,
            .mu = 1.25f, .slipRatio = 0.093f, .frontSlip = 0.101f, .rearSlip = 0.106f,
            .drag = 0.86f, .downforce = 0.90f,
            .driveFront = 0.265f, .finalDrive = 3.273f, .redline = 8700, .idle = 1100,
            .ratios = {3.909f, 2.438f, 1.810f, 1.458f, 1.185f, 0.967f, 0.844f},
            .torque = {340, 525, 647, 720, 621},
            .eye = {-0.040f, -0.365f, 0.946f},
            .rise = 0.044f, .lift = 1.05f, .nose = 2.62f, .bumpers = {-0.083f, 0.071f, 0.43f, 0.83f},
            .caliper = 0xe52819, .head = {2.36f, 0.728f, 0.626f}, .stop = {-2.37f, 0.655f, 0.668f}, .registration = "VA 900"
        }),
        drivetrain({
            .model = Model::Gannet, .name = "Gannet R8",
            .description = "Twin-turbo V8 built under the Net Lane flyover",
            .color = 0xFFD426,
            .length = 4.435f, .width = 2.007f, .height = 1.109f, .wheelbase = 2.655f, .track = 1.665f,
            .frontRadius = 0.334f, .rearRadius = 0.355f,
            .mass = 1275, .frontWeight = 0.425f, .cg = 0.418f,
            .frontRide = 2.1f, .rearRide = 2.17f, .frontBar = 18900, .rearBar = 12800,
            .mu = 1.26f, .slipRatio = 0.097f, .frontSlip = 0.107f, .rearSlip = 0.121f,
            .drag = 0.609f, .downforce = 0.525f,
            .driveFront = 0.15f, .finalDrive = 3.77f, .redline = 8880, .idle = 1060,
            .ratios = {3.19f, 2.108f, 1.655f, 1.355f, 1.152f, 0.996f, 0.864f},
            .eye = {-0.041f, -0.334f, 0.926f},
            .rise = 0.044f, .lift = 1.19f, .nose = 2.2175f, .bumpers = {0.016f, 0.007f, 0.59f, 0.768f},
            .caliper = 0xD33822, .head = {2.155f, 0.758f, 0.473f}, .stop = {-2.194f, 0.736f, 0.59f},
            .plate = {-2.201f, 0.f, 0.311f}, .tailpipe = {-2.223f, 0.58f, 0.499f}, .outlet = 0.064f, .registration = "NL 302"
        }, 817, 4470),
        drivetrain({
            .model = Model::Monarch, .name = "Monarch V12",
            .description = "West Quay coachbuilt long-nose V12",
            .color = 0x741A38,
            .length = 4.838f, .width = 2.03f, .height = 1.183f, .wheelbase = 2.882f, .track = 1.7f,
            .frontRadius = 0.349f, .rearRadius = 0.369f,
            .mass = 1552, .frontWeight = 0.501f, .cg = 0.449f,
            .frontRide = 1.60f, .rearRide = 1.70f, .frontBar = 14500, .rearBar = 10500,
            .mu = 1.20f, .slipRatio = 0.111f, .frontSlip = 0.112f, .rearSlip = 0.129f,
            .drag = 0.64f, .downforce = 0.267f,
            .driveFront = 0.f, .finalDrive = 3.61f, .redline = 9230, .idle = 1010,
            .ratios = {3.288f, 2.235f, 1.686f, 1.368f, 1.152f, 1.014f, 0.895f, 0.823f},
            .eye = {-0.385f, -0.375f, 0.995f},
            .rise = 0.05f, .lift = 1.065f, .nose = 2.419f, .bumpers = {0.016f, 0.007f, 0.69f, 0.866f},
            .caliper = 0xAD8E55, .head = {2.368f, 0.703f, 0.525f}, .stop = {-2.379f, 0.694f, 0.647f},
            .plate = {-2.401f, 0.f, 0.434f}, .tailpipe = {-2.424f, 0.715f, 0.249f}, .outlet = 0.055f, .registration = "WQ 079"
        }, 811, 6580),
        drivetrain({
            .model = Model::Relay, .name = "Relay Zero",
            .description = "Battery sprint record holder at the ferry relay",
            .color = 0xF2F0EB, .electric = true,
            .length = 4.722f, .width = 2.084f, .height = 1.098f, .wheelbase = 2.889f, .track = 1.729f,
            .frontRadius = 0.357f, .rearRadius = 0.369f,
            .mass = 1695, .frontWeight = 0.456f, .cg = 0.41f,
            .frontRide = 2.054f, .rearRide = 2.165f, .frontBar = 17200, .rearBar = 14300,
            .mu = 1.26f, .slipRatio = 0.098f, .frontSlip = 0.102f, .rearSlip = 0.122f,
            .drag = 0.544f, .downforce = 0.62f,
            .driveFront = 0.416f, .finalDrive = 7.65f, .redline = 21900, .idle = 0,
            .ratios = {1.f},
            .eye = {0.04f, -0.338f, 0.9f},
            .rise = 0.038f, .lift = 1.81f, .nose = 2.361f, .bumpers = {0.016f, 0.007f, 0.556f, 0.78f},
            .caliper = 0x38DAF8, .head = {2.294f, 0.781f, 0.446f}, .stop = {-2.316f, 0.77f, 0.625f},
            .plate = {-2.334f, 0.f, 0.289f}, .registration = "RK 814"
        }, 1380, 8125),
        drivetrain({
            .model = Model::Peregrine, .name = "Peregrine GT",
            .description = "Ten cylinders above the Sounding Bridge",
            .color = 0x2977C7,
            .length = 4.54f, .width = 1.998f, .height = 1.146f, .wheelbase = 2.716f, .track = 1.647f,
            .frontRadius = 0.337f, .rearRadius = 0.353f,
            .mass = 1395, .frontWeight = 0.423f, .cg = 0.438f,
            .frontRide = 2.11f, .rearRide = 2.2f, .frontBar = 19500, .rearBar = 11700,
            .mu = 1.26f, .slipRatio = 0.098f, .frontSlip = 0.119f, .rearSlip = 0.132f,
            .drag = 0.654f, .downforce = 0.58f,
            .driveFront = 0.f, .finalDrive = 3.88f, .redline = 9520, .idle = 1350,
            .ratios = {3.11f, 2.12f, 1.602f, 1.32f, 1.122f, 0.976f, 0.868f},
            .eye = {-0.045f, -0.358f, 0.954f},
            .rise = 0.04f, .lift = 1.238f, .nose = 2.27f, .bumpers = {0.016f, 0.007f, 0.41f, 0.791f},
            .caliper = 0xE6CD39, .head = {2.176f, 0.716f, 0.512f}, .stop = {-2.218f, 0.685f, 0.645f},
            .plate = {-2.22f, 0.f, 0.375f}, .tailpipe = {-2.231f, 0.f, 0.591f}, .outlet = 0.072f, .registration = "KL 029"
        }, 692, 7200),
        drivetrain({
            .model = Model::Caldera, .name = "Caldera X6",
            .description = "Kiln Works hybrid with a twin-turbo V6",
            .color = 0xEF5422,
            .length = 4.687f, .width = 2.07f, .height = 1.072f, .wheelbase = 2.786f, .track = 1.716f,
            .frontRadius = 0.341f, .rearRadius = 0.357f,
            .mass = 1348, .frontWeight = 0.449f, .cg = 0.395f,
            .frontRide = 2.298f, .rearRide = 2.395f, .frontBar = 20400, .rearBar = 14500,
            .mu = 1.36f, .slipRatio = 0.093f, .frontSlip = 0.098f, .rearSlip = 0.12f,
            .drag = 0.623f, .downforce = 0.907f,
            .driveFront = 0.239f, .finalDrive = 3.674f, .redline = 9530, .idle = 1320,
            .ratios = {3.123f, 2.186f, 1.714f, 1.352f, 1.138f, 0.994f, 0.878f},
            .eye = {-0.081f, -0.351f, 0.89f},
            .rise = 0.041f, .lift = 1.43f, .nose = 2.3435f, .bumpers = {0.016f, 0.007f, 0.54f, 0.866f},
            .caliper = 0xE73D1E, .head = {2.272f, 0.789f, 0.44f}, .stop = {-2.279f, 0.743f, 0.579f},
            .plate = {-2.323f, 0.f, 0.271f}, .tailpipe = {-2.291f, 0.225f, 0.611f}, .outlet = 0.067f, .registration = "KL 216"
        }, 897, 5320),
        drivetrain({
            .model = Model::Meridian, .name = "Meridian IX",
            .description = "Saltglass longtail with four rim motors",
            .color = 0x1B7773, .electric = true,
            .length = 4.972f, .width = 2.101f, .height = 1.121f, .wheelbase = 3.019f, .track = 1.736f,
            .frontRadius = 0.36f, .rearRadius = 0.38f,
            .mass = 1820, .frontWeight = 0.457f, .cg = 0.426f,
            .frontRide = 1.75f, .rearRide = 1.84f, .frontBar = 15500, .rearBar = 12000,
            .mu = 1.21f, .slipRatio = 0.101f, .frontSlip = 0.116f, .rearSlip = 0.128f,
            .drag = 0.481f, .downforce = 0.39f,
            .driveFront = 0.38f, .finalDrive = 6.86f, .redline = 20000, .idle = 0,
            .ratios = {1.f},
            .eye = {-0.21f, -0.349f, 0.934f},
            .rise = 0.046f, .lift = 1.42f, .nose = 2.486f, .bumpers = {0.016f, 0.007f, 0.699f, 0.844f},
            .caliper = 0xFFB968, .head = {2.419f, 0.773f, 0.482f}, .stop = {-2.439f, 0.773f, 0.643f},
            .plate = {-2.464f, 0.f, 0.365f}, .registration = "SG 623"
        }, 1520, 7470),
        drivetrain({
            .model = Model::Tern, .name = "Tern R",
            .description = "Open carbon speedster with a blown V8",
            .color = 0x61EAD1,
            .length = 4.349f, .width = 1.994f, .height = 1.039f, .wheelbase = 2.562f, .track = 1.658f,
            .frontRadius = 0.326f, .rearRadius = 0.345f,
            .mass = 1056, .frontWeight = 0.418f, .cg = 0.388f,
            .frontRide = 2.229f, .rearRide = 2.325f, .frontBar = 16700, .rearBar = 9500,
            .mu = 1.30f, .slipRatio = 0.096f, .frontSlip = 0.114f, .rearSlip = 0.128f,
            .drag = 0.663f, .downforce = 0.691f,
            .driveFront = 0.f, .finalDrive = 3.989f, .redline = 8530, .idle = 1130,
            .ratios = {3.015f, 1.99f, 1.566f, 1.249f, 1.054f, 0.958f, 0.847f},
            .eye = {-0.27f, -0.346f, 0.954f},
            .rise = 0.041f, .lift = 1.349f, .nose = 2.1745f, .bumpers = {0.016f, 0.007f, 0.585f, 0.795f},
            .caliper = 0xE85939, .head = {2.131f, 0.649f, 0.449f}, .stop = {-2.148f, 0.715f, 0.584f},
            .plate = {-2.149f, 0.f, 0.347f}, .tailpipe = {-2.178f, 0.36f, 0.46f}, .outlet = 0.055f, .registration = "BS 004"
        }, 691, 4930),
        drivetrain({
            .model = Model::Parallax, .name = "Parallax One",
            .description = "Helix crosswind prototype with four motors",
            .color = 0x8143CE, .electric = true,
            .length = 4.738f, .width = 2.1f, .height = 1.089f, .wheelbase = 2.801f, .track = 1.717f,
            .frontRadius = 0.345f, .rearRadius = 0.366f,
            .mass = 1542, .frontWeight = 0.433f, .cg = 0.387f,
            .frontRide = 2.21f, .rearRide = 2.31f, .frontBar = 18900, .rearBar = 12500,
            .mu = 1.28f, .slipRatio = 0.089f, .frontSlip = 0.102f, .rearSlip = 0.123f,
            .drag = 0.558f, .downforce = 0.682f,
            .driveFront = 0.371f, .finalDrive = 7.614f, .redline = 21800, .idle = 0,
            .ratios = {1.f},
            .eye = {0.005f, -0.314f, 0.906f},
            .rise = 0.037f, .lift = 1.67f, .nose = 2.369f, .bumpers = {0.016f, 0.007f, 0.473f, 0.813f},
            .caliper = 0x5CFADB, .head = {2.286f, 0.816f, 0.456f}, .stop = {-2.303f, 0.797f, 0.593f},
            .plate = {-2.307f, 0.f, 0.276f}, .registration = "HX 011"
        }, 1445, 8420),
        drivetrain({
            .model = Model::Marlin, .name = "Marlin X",
            .description = "Quay-built electric with open rim drive",
            .color = 0x067C99, .bike = true, .electric = true,
            .length = 2.25f, .width = 0.762f, .height = 1.08f, .wheelbase = 1.56f, .track = 0.f,
            .frontRadius = 0.333f, .rearRadius = 0.35f,
            .mass = 249, .frontWeight = 0.501f, .cg = 0.542f,
            .frontRide = 2.07f, .rearRide = 2.181f, .frontBar = 0, .rearBar = 0,
            .mu = 1.25f, .slipRatio = 0.105f, .frontSlip = 0.111f, .rearSlip = 0.123f,
            .drag = 0.285f, .downforce = 0.164f,
            .driveFront = 0.f, .finalDrive = 6.052f, .redline = 16700, .idle = 0,
            .ratios = {1.f},
            .eye = {0.065f, 0.f, 1.293f},
            .rise = 0.038f, .lift = 1.54f, .nose = 1.125f, .bumpers = {},
            .caliper = 0xF08921, .head = {0.91f, 0.052f, 0.863f}, .stop = {-1.067f, 0.062f, 0.786f},
            .plate = {-1.101f, 0.f, 0.674f}, .registration = "W 68"
        }, 480, 6990),
        drivetrain({
            .model = Model::Aster, .name = "Aster VX",
            .description = "Helix's narrow electric race bike",
            .color = 0xF4F0DB, .bike = true, .electric = true,
            .length = 2.26f, .width = 0.773f, .height = 1.098f, .wheelbase = 1.61f, .track = 0.f,
            .frontRadius = 0.31f, .rearRadius = 0.333f,
            .mass = 275, .frontWeight = 0.489f, .cg = 0.557f,
            .frontRide = 2.11f, .rearRide = 2.144f, .frontBar = 0, .rearBar = 0,
            .mu = 1.25f, .slipRatio = 0.096f, .frontSlip = 0.105f, .rearSlip = 0.117f,
            .drag = 0.307f, .downforce = 0.21f,
            .driveFront = 0.f, .finalDrive = 6.38f, .redline = 17750, .idle = 0,
            .ratios = {1.f},
            .eye = {0.057f, 0.f, 1.31f},
            .rise = 0.043f, .lift = 1.65f, .nose = 1.13f, .bumpers = {},
            .caliper = 0x21CAB2, .head = {0.975f, 0.091f, 0.793f}, .stop = {-1.067f, 0.06f, 0.842f},
            .plate = {-1.086f, 0.f, 0.651f}, .registration = "H 41"
        }, 500, 7200),
        drivetrain({
            .model = Model::Brontide, .name = "Brontide R12",
            .description = "Crown ascent champion with a 1200 cc twin",
            .color = 0xCA2831, .bike = true,
            .length = 2.152f, .width = 0.787f, .height = 1.114f, .wheelbase = 1.5f, .track = 0.f,
            .frontRadius = 0.316f, .rearRadius = 0.33f,
            .mass = 264, .frontWeight = 0.496f, .cg = 0.556f,
            .frontRide = 2.11f, .rearRide = 2.157f, .frontBar = 0, .rearBar = 0,
            .mu = 1.24f, .slipRatio = 0.107f, .frontSlip = 0.114f, .rearSlip = 0.126f,
            .drag = 0.36f, .downforce = 0.166f,
            .driveFront = 0.f, .finalDrive = 4.173f, .redline = 11540, .idle = 1320,
            .ratios = {2.636f, 1.922f, 1.488f, 1.25f, 1.066f, 0.96f},
            .eye = {0.073f, 0.f, 1.314f},
            .rise = 0.049f, .lift = 1.25f, .nose = 1.076f, .bumpers = {},
            .caliper = 0xDF9F25, .head = {0.847f, 0.083f, 0.869f}, .stop = {-1.056f, 0.063f, 0.811f},
            .plate = {-1.068f, 0.f, 0.707f}, .tailpipe = {-0.873f, 0.182f, 0.424f}, .outlet = 0.043f, .registration = "H 12"
        }, 280, 8270),
        // Both DCTs have cruising overdrives. Match effective drag to the road
        // speed target in sixth at unity drive gain. Mass includes a 78 kg driver.
        Spec{
            .model = Model::Stingray, .name = "Chevrolet Corvette Stingray",
            .description = "Z51 coupe with a mid-mounted 6.2L LT2 V8",
            .color = 0x2186EB,
            .length = 4.634f, .width = 1.934f, .height = 1.235f, .wheelbase = 2.722f, .track = 1.610f,
            .frontRadius = 0.327f, .rearRadius = 0.3455f,
            .mass = 1683, .frontWeight = 0.405f, .cg = 0.465f,
            .frontRide = 1.78f, .rearRide = 1.91f, .frontBar = 15500, .rearBar = 10500,
            .mu = 1.18f, .slipRatio = 0.103f, .frontSlip = 0.115f, .rearSlip = 0.126f,
            .drag = 0.975f, .downforce = 0.43f,
            .driveFront = 0.f, .finalDrive = 5.17f, .redline = 6500, .idle = 700, .maxSpeed = 184.f * MetersPerMile / 3600.f,
            .ratios = {2.905f, 1.759f, 1.220f, 0.878f, 0.653f, 0.508f, 0.397f, 0.329f},
            .torque = {350, 510, 595, 637, 542.3f},
            .eye = {-0.033f, -0.376f, 1.010f},
            .rise = 0.048f, .lift = 0.92f, .nose = 2.374f, .bumpers = {-0.057f, 0.057f, 0.52f, 0.79f},
            .caliper = 0xD62128, .head = {2.112f, 0.731f, 0.607f}, .stop = {-2.186f, 0.682f, 0.721f},
            .plate = {-2.223f, 0.f, 0.492f}, .tailpipe = {-2.254f, 0.735f, 0.288f}, .outlet = 0.045f, .registration = "C 51",
            .panelCenter = {1.595f, 0.f, 0.665f}, .panelHalf = {0.624f, 0.556f, 0.142f}
        },
        Spec{
            .model = Model::GoldWing, .name = "Honda Gold Wing Tour DCT",
            .description = "1833 cc flat-six with a seven-speed DCT",
            .color = 0x9D1937, .bike = true,
            .length = 2.615f, .width = 0.905f, .height = 1.430f, .wheelbase = 1.695f, .track = 0.f,
            .frontRadius = 0.3196f, .rearRadius = 0.3132f,
            .mass = 471, .frontWeight = 0.465f, .cg = 0.545f,
            .frontRide = 1.67f, .rearRide = 1.81f, .frontBar = 0, .rearBar = 0,
            .mu = 0.99f, .slipRatio = 0.115f, .frontSlip = 0.131f, .rearSlip = 0.139f,
            .drag = 1.f, .downforce = 0.f,
            .driveFront = 0.f, .finalDrive = 1.795f * 2.615f, .redline = 6000, .idle = 750, .maxSpeed = 180.f / 3.6f,
            .ratios = {2.166f, 1.695f, 1.304f, 1.038f, 0.820f, 0.666f, 0.522f},
            .torque = {190, 274, 310, 323, 282},
            .eye = {-0.078f, 0.f, 1.398f},
            .rise = 0.073f, .lift = 0.75f, .nose = 1.170f, .bumpers = {0.1375f, -0.1375f, 0.065f, 0.215f},
            .caliper = 0x898B8E, .head = {0.949f, 0.178f, 0.878f}, .stop = {-1.404f, 0.215f, 0.977f},
            .plate = {-1.384f, 0.f, 0.637f}, .tailpipe = {-1.192f, 0.322f, 0.340f}, .outlet = 0.049f, .registration = "W 18"
        }
    };
    static_assert(garage.size() == ModelCount);
    const auto index = static_cast<std::size_t>(model);
    return index < garage.size() ? garage[index] : garage.front();
}

} // namespace night

#pragma once
#include "../Drive/NSSkyport.h"
#include "../Drive/NSVehicle.h"
#include <cstdint>
#include <vector>

// Sounds made in code instead of from a recording. Mono at 48 kHz.
namespace night::host::synth {
using Sound = std::vector<std::int16_t>;
struct RoadEngine {
    Sound low, high;
    int lowRpm, highRpm;
};
RoadEngine roadEngine(Model model);
Sound nitro(); // Low combustion roar and the faster rotating stage mix independently.
Sound compressor(bool electric);
Sound turbine(); // Exhaust pressure, pitched separately from the intake.
Sound intakeFan();
Sound exhaust(int cylinders); // 6 lie flat, 9 and 18 stand in a star, 12 make a vee. Full power is near 1.75 times this pitch.
Sound airscrew(int blades, int props, bool contra, float revs); // At so many turns a second.
Sound bladeSlap(); // Main rotor, wake and tail rotor.
Sound droneMotors(); // A pair of electric rotors.
Sound gunshot(skyport::Family family, std::uint32_t seed);
Sound hitMarker(bool disabled);
Sound burner();   // Afterburner with the crackle of a fighter.
Sound buzzsaw();  // The fan of a big engine at full power, 40 turns a second.
Sound ionDrive();
Sound howl();     // Wing openings in a dive.
Sound buffet();   // Before and in a stall.
Sound sonicBoom();
Sound slipstream();
Sound groundStrike(bool crash);
Sound wheelsDown(); // Tires on a runway.
Sound gust();  // Air pushed aside by a car close by, seamless as a loop.
Sound shutter(); // A garage door on its rails with the motor above it, seamless as a loop.
Sound ahead(); // At a gate, before the best run.
Sound behind();
Sound finalLap();
Sound launch(); // GO.
Sound triumph(); // A win or a new best.
} // namespace night::host::synth

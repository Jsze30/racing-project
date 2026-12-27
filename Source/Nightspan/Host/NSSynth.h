#pragma once
#include <cstdint>
#include <vector>

// Sounds made in code instead of from a recording. Mono at 48 kHz.
namespace night::host::synth {
using Sound = std::vector<std::int16_t>;
Sound nitro(); // Low combustion roar and the faster rotating stage mix independently.
Sound compressor(bool electric);
Sound turbine(); // Exhaust pressure, pitched separately from the intake.
Sound intakeFan();
Sound slipstream();
Sound groundStrike(bool crash);
Sound gust();  // Air pushed aside by a car close by, seamless as a loop.
Sound shutter(); // A garage door on its rails with the motor above it, seamless as a loop.
Sound ahead(); // At a gate, before the best run.
Sound behind();
Sound finalLap();
Sound launch(); // GO.
Sound triumph(); // A win or a new best.
} // namespace night::host::synth

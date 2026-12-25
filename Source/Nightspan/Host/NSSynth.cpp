#include "Host/NSSynth.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace night::host::synth {
namespace {
constexpr float Rate = 48000.f, Turn = 6.2831853f;
using Wave = std::vector<float>;

Sound finish(const Wave& wave, float peak) {
    float top = 1.e-6f;
    for (const float x : wave) top = std::max(top, std::abs(x));
    Sound out;
    out.reserve(wave.size());
    for (const float x : wave) out.push_back(std::int16_t(std::lround(32767.f * peak * x / top)));
    return out;
}

// Noise through resonant bands, each with its center in hertz, its width as a share of that and its level.
struct Band { float center, width, level; };
Wave noise(float seconds, std::initializer_list<Band> bands) {
    // The tail beyond the end fades into the beginning, so the loop has no seam.
    const int count = int(seconds * Rate), fade = int(.25f * Rate);
    Wave out(count + fade);
    std::uint32_t seed = 0x5eed1234u;
    for (const Band& band : bands) {
        // A state-variable filter keeps its shape down to the lowest band.
        const float g = std::tan(.5f * Turn * band.center / Rate), k = band.width, a = 1.f / (1.f + g * (g + k));
        float low = 0, mid = 0;
        for (int i = -int(Rate / 4); i < int(out.size()); ++i) {
            seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
            const float white = float(seed) / 2147483648.f - 1.f;
            const float high = (white - low) * a, b = a * mid + g * high, l = low + g * b;
            mid = 2 * b - mid;
            low = 2 * l - low;
            // Even out the power that wider and higher bands let through.
            if (i >= 0) out[i] += band.level * k * b * std::sqrt(Rate / (band.center * k));
        }
    }
    for (int i = 0; i < fade; ++i) {
        const float t = .25f * Turn * float(i) / float(fade);
        out[i] = out[i] * std::sin(t) + out[count + i] * std::cos(t);
    }
    out.resize(count);
    return out;
}

// A struck tone: when it starts, its pitch, its level and how long it rings.
struct Note { float start, hertz, level, ring; };
Wave notes(float seconds, std::initializer_list<Note> score) {
    Wave out(std::size_t(seconds * Rate));
    for (const Note& note : score)
        for (std::size_t i = std::size_t(note.start * Rate); i < out.size(); ++i) {
            const float t = float(i) / Rate - note.start;
            const float strike = std::min(1.f, t / .004f) * std::exp(-t / note.ring);
            // The higher partials die first, as on a mallet instrument. Two strings a hair apart keep it warm.
            const auto partial = [&](float n, float level, float decay) {
                return level * std::exp(-t * decay / note.ring) *
                       (std::sin(Turn * note.hertz * n * t) + .6f * std::sin(Turn * note.hertz * n * 1.0024f * t));
            };
            out[i] += note.level * strike * (partial(1, 1, 0) + partial(2, .45f, 1.2f) + partial(3, .20f, 2.4f) + partial(4, .06f, 4));
        }
    // End in silence wherever the ringing stands.
    const std::size_t tail = std::min(out.size(), std::size_t(.03f * Rate));
    for (std::size_t i = 0; i < tail; ++i) out[out.size() - 1 - i] *= float(i) / float(tail);
    return out;
}

// All from one chord, so tones that meet still agree.
constexpr float A4 = 440.f, D5 = 587.33f, Fs5 = 739.99f, A5 = 880.f, D6 = 1174.66f, D4 = 293.66f;
} // namespace

Sound nitro() {
    Wave jet = noise(4.f, {{60, .9f, .60f}, {150, .8f, .74f}, {420, .7f, .72f}, {980, .7f, .60f}, {2300, .8f, .42f}, {5200, .9f, .24f}});
    // A flame is never quite even. Its roar comes from the slow turbulence in it.
    const Wave turbulence = noise(4.f, {{15, 1, 1}});
    float top = 0;
    for (const float x : turbulence) top = std::max(top, std::abs(x));
    for (std::size_t i = 0; i < jet.size(); ++i) jet[i] *= 1.f + .4f * turbulence[i] / top;
    return finish(jet, .8f);
}
Sound gust() {
    return finish(noise(2.f, {{130, .9f, .55f}, {420, .8f, .75f}, {900, .8f, .55f}, {2100, .9f, .26f}, {5200, .9f, .10f}}), .8f);
}
Sound shutter() {
    Wave out = noise(2.f, {{210, .5f, .30f}, {760, .5f, .26f}, {1900, .6f, .18f}, {4200, .7f, .10f}});
    float top = 0;
    for (const float x : out) top = std::max(top, std::abs(x));
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = float(i) / Rate;
        // Ten rollers a second pass the joints of the rail, over the hum of the motor.
        const float knock = std::exp(-22.f * std::fmod(t * 10.f, 1.f) / 10.f * 4.f);
        out[i] = out[i] / top * (.35f + .65f * knock) +
                 .16f * std::sin(Turn * 100 * t) + .10f * std::sin(Turn * 200 * t) + .05f * std::sin(Turn * 600 * t);
    }
    return finish(out, .7f);
}
Sound ahead() { return finish(notes(.62f, {{0, A5, .8f, .10f}, {.085f, D6, 1, .17f}}), .5f); }
Sound behind() { return finish(notes(.62f, {{0, D5, .8f, .10f}, {.085f, A4, 1, .17f}}), .5f); }
// The beeps of the countdown are plain tones at 988 Hz. This is the same tone an octave up, and longer.
Sound launch() {
    constexpr float seconds = .5f;
    Wave tone(std::size_t(seconds * Rate));
    for (std::size_t i = 0; i < tone.size(); ++i) {
        const float t = float(i) / Rate;
        tone[i] = std::sin(Turn * 1976.f * t) * std::min({1.f, t / .01f, (seconds - t) / .12f});
    }
    return finish(tone, .37f);
}
Sound finalLap() { return finish(notes(1.1f, {{0, A5, 1, .16f}, {.16f, A5, 1, .16f}, {.32f, D6, 1, .32f}}), .5f); }
Sound triumph() {
    return finish(notes(2.6f, {{0, D5, .7f, .22f}, {.11f, Fs5, .7f, .22f}, {.22f, A5, .8f, .24f},
                               {.36f, D4, .5f, .9f}, {.36f, A4, .5f, .9f}, {.36f, D5, .6f, .9f}, {.36f, Fs5, .6f, .8f}, {.36f, D6, 1, .8f}}), .6f);
}
} // namespace night::host::synth

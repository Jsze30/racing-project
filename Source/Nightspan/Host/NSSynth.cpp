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
    // A turbulent burner with enough low midrange to carry on laptop speakers.
    Wave jet = noise(4.f, {{51,.66f,.72f},{84,.52f,1.f},{146,.64f,.96f},{263,.69f,.66f},
                          {525,.74f,.39f},{1080,.8f,.22f},{2400,.83f,.12f},{4800,.93f,.045f}});
    const Wave turbulence = noise(4.f, {{9,.95f,.73f},{32,.86f,.36f}});
    for (std::size_t i=0;i<jet.size();++i) {
        const float pressure=1.f+.29f*std::tanh(2.2f*turbulence[i]);
        jet[i]=std::tanh(.68f*jet[i]*pressure);
    }
    return finish(jet,.78f);
}

Sound compressor(bool electric) {
    // The rotor, its blade passes and the wake beating against the stator.
    // Integral revolutions over the loop keep all of the partials continuous at the join.
    Wave stage=electric ? noise(3.f,{{130,.19f,.6f},{370,.18f,.42f},{810,.24f,.22f},{1680,.35f,.09f}})
                        : noise(3.f,{{101,.39f,.8f},{206,.28f,.63f},{470,.38f,.38f},{915,.24f,.28f},{2110,.62f,.18f}});
    for (std::size_t i=0;i<stage.size();++i) {
        const double phase=6.283185307179586*double(i)/Rate;
        const double shaft=(electric ? 129. : 93.)*phase+.26*std::sin(3*phase)+.05*std::sin(11*phase);
        const double blade=(electric ? 5. : 7.)*shaft+.42*std::sin(17*phase);
        const double beat=std::sin(phase*(electric ? 9. : 21.));
        const double hum=.36*std::sin(shaft)+.21*std::sin(2*shaft+.65*beat);
        const double whine=.15*std::sin(blade)+.05*std::sin(2*blade+beat);
        const double core=electric ? (1.+.25*beat)*(hum+whine)+.11*std::sin(3*shaft)
                                   : .6*hum+.57*whine+.092*std::sin(shaft*3.+beat);
        stage[i]=std::tanh(.63f*stage[i]+float(core));
    }
    return finish(stage,.71f);
}
Sound turbine() {
    Wave exhaust = noise(5.f, {{62,.58f,.77f},{112,.5f,1.f},{185,.63f,.76f},{345,.8f,.42f},
                              {710,.84f,.23f},{1700,.93f,.11f},{3600,.95f,.055f}});
    // A broad, warm jet with a little shaft vibration through the mounts.
    for (std::size_t i = 0; i < exhaust.size(); ++i) {
        const double phase = 6.283185307179586 * double(i) / Rate;
        const double shaft = 87 * phase + .31 * std::sin(2.2 * phase);
        exhaust[i] = std::tanh(.56f * exhaust[i] + float(.22 * std::sin(shaft) + .13 * std::sin(2 * shaft)));
    }
    return finish(exhaust, .74f);
}

Sound intakeFan() {
    Wave fan = noise(3.f, {{265,.29f,.37f},{590,.19f,.28f},{1090,.13f,.24f},
                         {2130,.32f,.14f},{4100,.85f,.11f}});
    // Blade passes through uneven inlet air. All rates close over three seconds.
    for (std::size_t i = 0; i < fan.size(); ++i) {
        const double phase = 6.283185307179586 * double(i) / Rate;
        const double rotor = 119 * phase + .08 * std::sin(4 * phase);
        const double blades = 9 * rotor + .26 * std::sin(31 * phase);
        fan[i] += float(.21 * std::sin(rotor) + .14 * std::sin(3 * rotor) +
                        .11 * std::sin(blades) + .042 * std::sin(2 * blades));
    }
    return finish(fan, .68f);
}

Sound slipstream() {
    Wave air = noise(6.f, {{49,.73f,.31f},{185,.91f,.48f},{480,.85f,.68f},
                          {1150,.9f,.56f},{2700,.95f,.35f},{5600,.95f,.18f}});
    const Wave buffet = noise(6.f, {{3,.95f,1.f},{14,.8f,.38f}});
    for (std::size_t i = 0; i < air.size(); ++i)
        air[i] *= 1.f + .28f * std::tanh(buffet[i]);
    return finish(air, .77f);
}

Sound groundStrike(bool crash) {
    Wave out = noise(crash ? 1.15f : .54f, {{64,.53f,1.f},{137,.61f,.82f},{310,.6f,.58f},
                                           {840,.81f,.45f},{2340,.76f,.36f},{5100,.87f,.23f}});
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = float(i) / Rate;
        // The strut unloads under a brief tire chirp. A strike leaves a longer tearing tail.
        const float thud = std::sin(Turn * (53.f * t + 1.45f * (1.f - std::exp(-25.f * t))));
        const float chirp = std::sin(Turn * (1080.f - 730.f * t) * t);
        const float body = crash ? .76f * out[i] : .38f * out[i] + .21f * chirp;
        out[i] = std::min(1.f, 500.f * t) * std::tanh(body * std::exp(-(crash ? 6.f : 21.f) * t) +
                                                     .84f * thud * std::exp(-(crash ? 9.f : 15.f) * t));
    }
    return finish(out, .82f);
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

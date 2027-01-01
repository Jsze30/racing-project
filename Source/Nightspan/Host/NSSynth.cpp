#include "NSSynth.h"

#include <algorithm>
#include <array>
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
Wave noise(float seconds, std::initializer_list<Band> bands, std::uint32_t seed = 0x5eed1234u, bool loop = true) {
    // The tail beyond the end fades into the beginning, so the loop has no seam.
    const int count = int(seconds * Rate), fade = loop ? int(.25f * Rate) : 0;
    Wave out(count + fade);
    for (const Band& band : bands) {
        // A state-variable filter keeps its shape down to the lowest band.
        const float g = std::tan(.5f * Turn * band.center / Rate), k = band.width, a = 1.f / (1.f + g * (g + k));
        float low = 0, mid = 0;
        // A one-shot only needs enough lead-in to settle its filters.
        for (int i = -int(loop ? Rate / 4 : Rate / 40); i < int(out.size()); ++i) {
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

struct Dice {
    std::uint32_t seed;
    float operator()() {seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return float(seed) / 4294967296.f;} // 0 to 1.
};

// Lets a loop resound in pipes and hulls. It goes round twice, so the kept pass runs on into its own beginning.
Wave resound(const Wave& in, float dry, std::initializer_list<Band> bands) {
    Wave out(in.size());
    for (std::size_t i = 0; i < in.size(); ++i) out[i] = dry * in[i];
    for (const Band& band : bands) {
        const float g = std::tan(.5f * Turn * band.center / Rate), k = band.width, a = 1.f / (1.f + g * (g + k));
        float low = 0, mid = 0;
        for (int pass = 0; pass < 2; ++pass)
            for (std::size_t i = 0; i < in.size(); ++i) {
                const float b = a * mid + g * (in[i] - low) * a, l = low + g * b;
                mid = 2 * b - mid;
                low = 2 * l - low;
                if (pass) out[i] += band.level * k * b;
            }
    }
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

Sound carExhaust(Model model, int rpm) {
    const bool six = model == Model::Headland, flat = model == Model::Alder;
    const bool light = model == Model::Civic, hybrid = model == Model::Vale;
    // Whole four-stroke cycles. The two takes of each engine share the same cylinders.
    constexpr int seconds = 3;
    const int cylinders = six ? 6 : 4, strokes = cylinders * rpm * seconds / 120;
    Dice dice{0x98c321u + std::uint32_t(model)};
    std::array<float, 6> push{};
    for (float& force : push) force = .91f + .18f * dice();
    const Wave breath = noise(seconds, {{570,.85f,.6f},{1250,.8f,.45f},{2750,.94f,.24f}}, dice.seed);
    Wave pipe(breath.size());
    const float fall = Rate * (light ? .0014f : hybrid ? .0028f : six ? .0018f : .0022f);
    const float rise = Rate * (light ? .00016f : hybrid ? .00045f : .00026f);
    // Balance the returning pressure wave so the firing train has no DC offset.
    const float crossing = fall + rise * fall / (rise + fall);
    for (int i = 0; i < strokes; ++i) {
        // Unequal runners on the flat four group the exhaust pulses in pairs.
        const float delay = flat && i % 4 < 2 ? .00115f * Rate : 0.f;
        const float at = (i + .03f * dice()) * float(pipe.size()) / strokes + delay;
        const float bank = i % 2 ? (six ? .77f : flat ? .68f : 1.f) : 1.f;
        const float force = bank * push[i % cylinders] * (.93f + .14f * dice());
        for (int j = int(std::ceil(at)); j - at < 10.f * fall; ++j) {
            const float t = j - at;
            const float pressure = (1.f - std::exp(-t / rise)) * (1.f - t / crossing) * std::exp(-t / fall);
            const auto k = std::size_t(j) % pipe.size();
            pipe[k] += force * pressure * (1.f + .33f * breath[k]);
        }
    }
    // Keep the body and exhaust resonances fixed while the firing frequency rises.
    const Wave out = light  ? resound(pipe,.28f,{{112,.65f,.6f},{258,.41f,1.f},{570,.53f,.78f},{1160,.62f,.39f}})
                   : flat   ? resound(pipe,.18f,{{72,.49f,1.f},{137,.53f,.9f},{310,.38f,.66f},{760,.64f,.34f}})
                   : hybrid ? resound(pipe,.09f,{{99,.72f,.69f},{190,.61f,1.f},{390,.66f,.34f}})
                   : six    ? resound(pipe,.15f,{{83,.66f,1.f},{175,.5f,.94f},{354,.48f,.78f},{690,.51f,.41f}})
                            : resound(pipe,.21f,{{94,.6f,.84f},{204,.39f,1.f},{430,.49f,.76f},{870,.58f,.35f}});
    return finish(out,.72f);
}

Sound tractionMotor(int turnsPerSecond) {
    Wave motor = noise(3.f, {{155,.54f,.42f},{470,.46f,.22f},{1220,.38f,.08f}});
    for (std::size_t i = 0; i < motor.size(); ++i) {
        const double t = 6.283185307179586 * double(i) / Rate;
        const double shaft = turnsPerSecond * t + .016 * std::sin(3 * t);
        const double field = 4 * shaft + .1 * std::sin(shaft);
        motor[i] = .36f * motor[i] + float(.17 * std::sin(shaft) + .32 * std::sin(field)
                                          + .081 * std::sin(2 * field) + .035 * std::sin(17 * shaft));
    }
    return finish(motor,.59f);
}
} // namespace

RoadEngine roadEngine(Model model) {
    if (model == Model::Model3) {
        constexpr int low = 54, high = 160;
        return {tractionMotor(low), tractionMotor(high), low * 60, high * 60};
    }
    constexpr int idle = 1200, cruise = 3600;
    return {carExhaust(model,idle), carExhaust(model,cruise), idle, cruise};
}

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

Sound exhaust(int cylinders) {
    // One working cycle is two turns of the crank. Every engine reaches full power near 1.75 times this pitch.
    const bool vee = cylinders == 12, flat = cylinders == 6, twin = cylinders == 18;
    constexpr float seconds = 3.f;
    const int cycles = vee ? 43 : cylinders == 9 ? 33 : 39, strokes = cycles * cylinders;
    Wave pulse(std::size_t(seconds * Rate));
    const Wave gas = noise(seconds, {{700,.9f,.5f},{1900,.9f,.42f},{4600,.9f,.3f}});
    // No two cylinders push alike, which gives each engine its beat at half the crank's speed.
    Dice dice{0x71c3u + std::uint32_t(cylinders)};
    std::array<float, 18> push{};
    for (float& x : push) x = 1.f + (vee ? .20f : flat ? .26f : .34f) * (2 * dice() - 1);
    // The banks of a vee and the sides of a flat engine take turns, with one of them farther away.
    for (int i = 1; i < cylinders && (vee || flat); i += 2) push[std::size_t(i)] *= vee ? .74f : .66f;
    const float rise = (vee ? .00022f : twin ? .00030f : .00028f) * Rate, fall = (vee ? .0021f : flat ? .0026f : twin ? .0026f : .0034f) * Rate;
    const float hiss = vee ? .62f : flat ? .6f : .7f;
    for (int i = 0; i < strokes; ++i) {
        const float at = (float(i) + (vee ? .05f : .09f) * (dice() - .5f)) * float(pulse.size()) / float(strokes);
        const float force = push[std::size_t(i % cylinders)] * (.86f + .28f * dice());
        const int from = int(std::ceil(at));
        for (int j = from; float(j) - at < 7 * fall; ++j) {
            const float t = float(j) - at;
            // The valve cracks open, then the column of gas swings back once.
            const float bang = (1 - std::exp(-t / rise)) * std::exp(-t / fall) - .42f * (1 - std::exp(-t / fall)) * std::exp(-.42f * t / fall);
            const std::size_t k = std::size_t(j + int(pulse.size())) % pulse.size();
            pulse[k] += force * (bang + hiss * std::max(0.f, bang) * gas[k]);
        }
    }
    Wave out = vee  ? resound(pulse, .55f, {{88,.8f,.7f},{205,.45f,.9f},{430,.4f,.95f},{890,.45f,.8f},{1850,.6f,.55f},{3300,.7f,.35f}})
             : flat ? resound(pulse, .5f, {{76,.7f,.35f},{170,.45f,.8f},{345,.35f,1.7f},{690,.4f,1.6f},{1450,.5f,1.1f},{2800,.7f,.5f}})
             : twin ? resound(pulse, .34f, {{64,.7f,1.1f},{128,.45f,1.2f},{265,.45f,1.f},{520,.5f,.72f},{1150,.6f,.45f}})
                    : resound(pulse, .42f, {{58,.7f,.5f},{105,.5f,.6f},{225,.4f,1.6f},{480,.45f,1.5f},{1000,.5f,.9f},{2100,.7f,.4f}});
    float power = 0;
    for (const float x : out) power += x * x;
    const float level = .62f / std::sqrt(power / float(out.size()));
    // The supercharger sings over the two big ones.
    const double song = std::round((vee ? 1250. : 860.) * seconds) / seconds;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const double phase = 6.283185307179586 * double(i) / Rate;
        out[i] = std::tanh(level * out[i]) + (vee || twin ? float(.022 * std::sin(song * phase + .5 * std::sin(4 * phase))) : 0.f);
    }
    return finish(out, .8f);
}

Sound airscrew(int blades, int props, bool contra, float revs) {
    // Each blade slaps the air once a turn. Several propellers never keep quite the same time and beat against each other.
    constexpr float seconds = 4.f;
    std::array<float, 2048> chop{};
    float top = 0;
    for (int m = 1; m <= 14; ++m)
        for (std::size_t i = 0; i < chop.size(); ++i)
            chop[i] += std::pow(float(m), -.72f) * std::exp(-.13f * float(m)) * std::sin(Turn * float(m) * float(i) / float(chop.size()) + .35f * float(m));
    for (const float x : chop) top = std::max(top, std::abs(x));
    Wave wash = noise(seconds, {{310,.8f,.40f},{760,.8f,.46f},{1800,.9f,.36f},{4200,.9f,.2f}});
    for (float& x : wash) x /= std::sqrt(float(props));
    Wave out(wash.size());
    for (int p = 0; p < props; ++p) {
        constexpr float drift[]{0, 1, -1, 2}, share[]{1, .85f, .62f, .55f};
        const double turns = std::round(revs * seconds) + (contra ? 0.f : drift[p]);
        const double lead = contra ? .5 / blades * p : .137 * p;
        for (std::size_t i = 0; i < out.size(); ++i) {
            const double pass = (turns * double(i) / double(out.size()) + lead) * blades, x = pass - std::floor(pass);
            const int blade = int(std::int64_t(pass) % blades);
            // No blade is a perfect copy of the next.
            const float slap = chop[std::size_t(x * chop.size())] / top * (blade == 0 ? 1.12f : blade == 1 ? .93f : 1.f);
            out[i] += share[p] * (.62f * slap + wash[i] * (props > 1 ? .85f : 1.f) * (.16f + .34f * std::max(0.f, slap)));
        }
    }
    for (float& x : out) x = std::tanh((props > 1 && !contra ? .95f : 1.25f) * x);
    return finish(out, .78f);
}

Sound bladeSlap() {
    constexpr float seconds = 4.f;
    Wave wake = noise(seconds, {{71,.66f,.56f},{145,.7f,.75f},{310,.8f,.68f},{740,.85f,.42f},{1600,.87f,.23f},{3300,.9f,.09f}});
    const Wave tip = noise(seconds, {{940,.74f,.37f},{2270,.72f,.61f},{4650,.83f,.42f}}, 0x76802u);
    Wave pressure(wake.size());
    Dice dice{0x6ab291u};
    // Four blades, two of them cutting harder. The tip meets the previous blade's
    // wake just after the main pulse. Wrap both passes through the loop seam.
    constexpr float force[]{1.f,.70f,.91f,.64f};
    for (int pass = 0; pass < 64; ++pass) {
        const float push = force[pass % 4] * (.91f + .18f * dice());
        const int at = int((float(pass) + .03f * dice()) * Rate / 16.f);
        const float lag = .005f + .004f * dice(), bite = .54f + .46f * dice();
        for (int j = 0; j < int(.08f * Rate); ++j) {
            const std::size_t k = std::size_t(at + j) % pressure.size();
            const float t = float(j) / Rate, u = std::max(0.f, t - lag);
            const float beat = std::exp(-105.f * t) * std::sin(Turn * (62.f * t + .23f * (1.f - std::exp(-510.f * t))));
            // A narrow pressure reversal and torn air above the low blade beat.
            // Opening the rotor filter under load uncovers this edge.
            const float snap = std::min(1.f, 4400.f * u) * std::exp(-510.f * u);
            const float slap = std::exp(-300.f * u) * std::sin(Turn * 285.f * u)
                             + bite * snap * (1.3f * tip[k] + .62f * std::sin(Turn * 820.f * u));
            const float gust = std::min(1.f, 580.f * t) * std::exp(-83.f * t) + .38f * std::abs(slap);
            pressure[k] += push * (beat + .58f * slap + .62f * gust * wake[k]);
        }
    }
    Wave out = resound(pressure, .68f, {{67,.58f,.5f},{137,.48f,.68f},{255,.53f,.48f},{540,.65f,.25f}});
    for (std::size_t i = 0; i < out.size(); ++i) {
        const double phase = 6.283185307179586 * double(i) / Rate;
        const double tail = 103.5 * phase + .27 * std::sin(4 * phase) + .46 * std::sin(1.25 * phase);
        out[i] = std::tanh(1.48f * out[i] + .12f * wake[i] + float(.10 * std::sin(tail) + .054 * std::sin(2 * tail)));
    }
    return finish(out, .76f);
}

Sound droneMotors() {
    Wave out = noise(3.f, {{168,.35f,.42f},{345,.39f,.53f},{620,.6f,.42f},{1110,.8f,.3f},{2650,.88f,.17f},{4900,.9f,.06f}});
    // Two shafts hunting slightly about the same speed. Blade passes carry the
    // buzz, with a quieter electrical whine at seven pole pairs per turn.
    for (std::size_t i = 0; i < out.size(); ++i) {
        const double phase = 6.283185307179586 * double(i) / Rate;
        const double trim = .68 * std::sin(phase * 5 / 3) + .17 * std::sin(phase * 8);
        const double a = 117 * phase + trim + .08 * std::sin(13 * phase);
        const double b = (355. / 3.) * phase - .73 * trim + .1 * std::sin(9 * phase);
        const auto motor = [](double shaft) {
            const double blade = 2 * shaft + .09 * std::sin(shaft);
            return .14 * std::sin(shaft) + .30 * std::sin(blade) + .12 * std::sin(2 * blade + .42) +
                   .065 * std::sin(3 * blade + .81) + .082 * std::sin(7 * shaft) + .035 * std::sin(14 * shaft + .91);
        };
        const double air = .43 + .15 * std::sin(2 * a) + .12 * std::sin(2 * b) + .06 * std::sin(a - b);
        out[i] = std::tanh(float(motor(a) + .78 * motor(b) + air * out[i]));
    }
    return finish(out, .69f);
}

Sound gunshot(skyport::Family family, std::uint32_t seed) {
    // A short, hard drone action, a deeper helicopter cannon and a fast cycling plane gun.
    const bool drone = family == skyport::Family::Drone, heavy = family == skyport::Family::Helicopter;
    const float seconds = drone ? .215f : heavy ? .335f : .29f;
    Dice dice{seed ^ 0x976f13bu};
    const float size = (drone ? 1.38f : heavy ? .84f : 1.f) * (.96f + .08f * dice());
    const float latch = (.027f + .009f * dice()) / size, wall = .047f + .014f * dice();
    Wave out = noise(seconds, {{810*size,.76f,.56f},{1920*size,.78f,.72f},{3750,.83f,.58f},{6900,.87f,.32f}}, seed, false);
    const Wave body = noise(seconds, {{92*size,.62f,.62f},{182*size,.68f,.85f},{370*size,.73f,.63f},{690,.84f,.34f}}, seed ^ 0xbef19u, false);
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = float(i) / Rate, u = t * size;
        // The leading shock gives way to a pitched pressure drop and the mount kicking back.
        const float front = (1.f - 8700.f * u) * std::exp(-5400.f * u);
        const float crack = 1.85f * front + out[i] * (1.14f * std::exp(-210.f * u) + .38f * std::exp(-68.f * u));
        const float recoil = std::sin(Turn * (77.f * u + 1.42f * (1.f - std::exp(-152.f * u))));
        const float mount = std::sin(Turn * 183.f * u) * std::exp(-69.f * u);
        const float blast = (drone ? .77f : heavy ? 1.14f : 1.f) *
                            ((1.08f * recoil + .67f * body[i]) * std::exp(-39.f * u) + .45f * mount);
        // The bolt runs back, then seats. Both clicks finish inside one firing interval.
        const auto click = [&](float at, float hz) {
            const float age = std::max(0.f, t - at) * size;
            return std::min(1.f, 6200.f * age) * std::exp(-350.f * age) *
                   (out[i] + .8f * std::sin(Turn * hz * age));
        };
        const float bolt = (drone ? .58f : .37f) * click(latch, 1290.f) + (heavy ? .41f : .22f) * click(1.66f * latch, 735.f);
        const float echo = std::max(0.f, t - wall);
        const float tail = std::min(1.f, 240.f * echo) * std::exp(-19.f * size * echo) *
                           (.31f * body[i] + .21f * out[i] * std::exp(-61.f * echo));
        out[i] = std::min({1.f, t * 9000.f, (seconds - t) * 52.f}) * std::tanh(crack + blast + bolt + tail);
    }
    return finish(out, .79f);
}

Sound hitMarker(bool disabled) {
    // A metal tick in the gap behind the muzzle crack. A disabling hit breaks
    // through the plate with a second, lower impact that outlasts the next round.
    const float seconds = disabled ? .265f : .087f;
    Wave out = noise(seconds, {{1170,.72f,.44f},{3180,.71f,.62f},{5410,.82f,.41f}}, 0x53a71u, false);
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = std::max(0.f, float(i) / Rate - .017f);
        const float ring = std::sin(Turn * 1650.f * t) + .57f * std::sin(Turn * 2635.f * t);
        float strike = std::min(1.f, t * 3000.f) * (ring * std::exp(-78.f * t) + out[i] * std::exp(-280.f * t));
        if (disabled) {
            const float u = std::max(0.f, t - .039f);
            const float tear = std::sin(Turn * (355.f * u + 3.4f * (1.f - std::exp(-68.f * u))));
            const float plate = std::sin(Turn * 921.f * u) + .58f * std::sin(Turn * 2138.f * u);
            strike += std::min(1.f, 2050.f * u) * (1.26f * tear * std::exp(-31.f * u) +
                      .81f * plate * std::exp(-22.f * u) + out[i] * std::exp(-84.f * u));
        }
        out[i] = std::min(1.f, (seconds - float(i) / Rate) * 80.f) * std::tanh(strike);
    }
    return finish(out, .65f);
}

Sound burner() {
    // The roar behind an afterburner, torn by the sharp fronts that make a fighter crackle.
    Wave out = noise(4.f, {{50,.7f,.55f},{96,.6f,.8f},{178,.7f,.85f},{350,.8f,.66f},{780,.9f,.40f},{1900,.9f,.2f}});
    const Wave surge = noise(4.f, {{5,.9f,1.f},{17,.8f,.6f}});
    Wave crackle(out.size());
    Dice dice{0x2f6e2bu};
    for (int i = 0; i < 900; ++i) {
        const std::size_t at = std::size_t(dice() * float(out.size() - 1));
        const float size = .3f + 1.5f * std::pow(dice(), 4.f), length = (.0009f + .0036f * dice()) * Rate;
        for (int j = 0; j < int(length); ++j) crackle[(at + std::size_t(j)) % out.size()] += size * std::min(1.f, float(j) / 4) * (1 - 1.9f * float(j) / length);
    }
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = std::tanh(.44f * out[i] * (1 + .24f * std::tanh(surge[i])) + .62f * crackle[i] * (1 + .5f * std::tanh(surge[i])));
    return finish(out, .82f);
}

Sound buzzsaw() {
    // Every blade tip of a big fan drags its own shock along, no two alike, so the whole shaft can be heard.
    constexpr int blades = 38;
    constexpr double shaft = 40;
    Dice dice{0x51ed27u};
    std::array<float, blades> shock{}, gap{};
    for (int i = 0; i < blades; ++i) {shock[std::size_t(i)] = .1f + 1.5f * dice() * dice(); gap[std::size_t(i)] = .8f * (dice() - .5f);}
    Wave saw(std::size_t(3 * Rate));
    for (int engine = 0; engine < 2; ++engine)
        for (std::size_t i = 0; i < saw.size(); ++i) {
            const double turn = (shaft + engine / 3.) * double(i) / Rate * blades;
            const int blade = int(std::int64_t(turn) % blades);
            const float x = float(turn - std::floor(turn)), edge = .5f + gap[std::size_t(blade)];
            const float tooth = x < edge ? .5f - x / edge * .5f : (x - edge) / (1 - edge) * .5f - .5f;
            saw[i] += (engine ? .7f : 1.f) * shock[std::size_t((blade + 11 * engine) % blades)] * tooth;
        }
    Wave out = resound(saw, 0, {{118,.5f,1.6f},{245,.4f,2.f},{420,.4f,1.6f},{660,.35f,.8f}});
    const Wave air = noise(3.f, {{240,.8f,.4f},{900,.9f,.3f},{2600,.9f,.14f}});
    float power = 0;
    for (const float x : out) power += x * x;
    const float level = .5f / std::sqrt(power / float(out.size()));
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = std::tanh(level * out[i] + .16f * air[i]);
    return finish(out, .74f);
}

Sound ionDrive() {
    // Coils in a slow phase dance: an open fifth over a deep pulse, with charged air on top.
    Wave out = noise(4.f, {{1150,.10f,.10f},{2300,.14f,.10f},{5200,.6f,.05f}});
    for (std::size_t i = 0; i < out.size(); ++i) {
        const double phase = 6.283185307179586 * double(i) / Rate;
        const double sway = std::sin(.25 * phase), throb = .5 + .5 * std::sin(9 * phase + .8 * sway);
        double sum = 0;
        constexpr double ratio[]{1, 1.5, 2, 3, 4, 6, 8}, level[]{.5, .34, .36, .22, .15, .10, .05};
        for (int n = 0; n < 7; ++n) {
            const double f = 96 * ratio[n];
            sum += level[n] * (std::sin(f * phase + .9 * sway * n) + .8 * std::sin((f + .5 * (n + 1)) * phase + n)) * (n > 2 ? .55 + .45 * std::sin((.5 + .25 * n) * phase + n) : 1);
        }
        out[i] = std::tanh(float(.62 * sum * (.72 + .28 * throb)) + out[i] * float(.5 + throb));
    }
    return finish(out, .72f);
}

Sound howl() {
    // Air over the openings of a wing in a fast dive.
    Wave out = noise(4.f, {{610,.035f,1.f},{655,.06f,.5f},{1225,.05f,.42f},{1840,.07f,.2f},{900,.8f,.10f}});
    const Wave sway = noise(4.f, {{2,.9f,1.f}});
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = std::tanh(.8f * out[i] * (1 + .3f * std::tanh(sway[i])));
    return finish(out, .7f);
}

Sound buffet() {
    // Torn air beats on the wings about a dozen times a second, never evenly.
    Wave out = noise(3.f, {{47,.6f,1.f},{88,.6f,.95f},{170,.6f,.8f},{390,.8f,.5f},{950,.9f,.2f}});
    Wave beat(out.size());
    Dice dice{0x9e11u};
    for (int i = 0; i < 37; ++i) {
        const std::size_t at = std::size_t((float(i) + .55f * dice()) / 37.f * float(out.size() - 1));
        const float force = .5f + .8f * dice();
        for (int j = 0; j < 9000; ++j) beat[(at + std::size_t(j)) % beat.size()] += force * std::min(1.f, float(j) / 140) * std::exp(-float(j) / 1500);
    }
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = std::tanh(.7f * out[i] * (.12f + beat[i]));
    return finish(out, .8f);
}

Sound sonicBoom() {
    // The shocks off nose and tail arrive as one double crack, then the sky rolls.
    Wave out = noise(2.2f, {{38,.8f,1.f},{72,.7f,.9f},{150,.8f,.6f},{420,.9f,.22f}});
    for (std::size_t i = 0; i < out.size(); ++i) {
        const float t = float(i) / Rate;
        const auto shock = [&](float at) {
            const float u = t - at;
            return u < 0 ? 0.f : std::min(1.f, u / .0006f) * (std::exp(-u / .011f) * (1.f - u / .013f) + .55f * std::exp(-u / .06f) * std::sin(Turn * 61 * u));
        };
        out[i] = std::tanh(1.5f * shock(.004f) + 1.25f * shock(.098f) + .42f * out[i] * std::min(1.f, t / .05f) * std::exp(-2.1f * t));
        out[i] *= std::min(1.f, (2.2f - t) / .2f);
    }
    return finish(out, .86f);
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

Sound wheelsDown() {
    // Both main wheels are dragged up to speed one after the other, then the struts take the weight.
    Wave rubber = noise(.62f, {{980,.10f,1.f},{1130,.12f,.7f},{1960,.14f,.5f},{3100,.8f,.22f}});
    const Wave body = noise(.62f, {{62,.6f,1.f},{128,.6f,.9f},{300,.7f,.5f},{820,.9f,.3f}});
    for (std::size_t i = 0; i < rubber.size(); ++i) {
        const float t = float(i) / Rate;
        const auto screech = [&](float at, float length) {
            const float u = (t - at) / length;
            return u < 0 ? 0.f : std::min(1.f, 25 * u) * std::exp(-2.6f * u * u);
        };
        const auto thump = [&](float at) {
            const float u = t - at;
            return u < 0 ? 0.f : std::min(1.f, 300 * u) * std::exp(-17 * u) * (std::sin(Turn * (58 * u + 1.1f * (1 - std::exp(-28 * u)))) + .5f * body[i]);
        };
        rubber[i] = std::tanh(.52f * rubber[i] * (screech(0, .10f) + .8f * screech(.055f, .13f)) + .95f * (thump(.012f) + .7f * thump(.07f)));
        rubber[i] *= std::min(1.f, (.62f - t) / .08f);
    }
    return finish(rubber, .82f);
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

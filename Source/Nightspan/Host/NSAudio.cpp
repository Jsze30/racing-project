#include "Host/NSPresentation.h"

#include "Audio.h"
#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/ReverbEffect.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/StrongObjectPtrTemplates.h"
#include <utility>

namespace night::host {
namespace {
constexpr int32 SampleRate = 48000;
constexpr int32 BytesPerSecond = SampleRate * sizeof(int16);
// The Mac mixer includes platform headroom and a mono-to-stereo pan law.
// Leave room for an impact on top of a full-throttle tunnel pass.
constexpr float MixGain = 3.15f;

// The actor owns the component, which in turn keeps its current wave alive.
// Only the engine's procedural FIFO crosses the audio thread boundary.
class Track {
    TWeakObjectPtr<UAudioComponent> component;
    TArray<uint8> storage;
    TConstArrayView<uint8> pcm;
    // Allow a quarter second of audio consumption even at twice source pitch.
    int32 cursor = 0, reserve = BytesPerSecond / 2;
    float gain = 0.f, pitch = 1.f, cutoff = 18000.f;
    bool suspended = false;

    USoundWaveProcedural* startWave(UAudioComponent* output, bool loop) {
        auto* wave = NewObject<USoundWaveProcedural>(output);
        wave->SetSampleRate(SampleRate, false);
        wave->NumChannels = 1;
        wave->bLooping = loop;
        wave->Duration = loop ? INDEFINITELY_LOOPING_DURATION : float(pcm.Num()) / BytesPerSecond;
        output->SetSound(wave);
        return wave;
    }

    void refill(USoundWaveProcedural* wave) {
        const int32 queued = wave->GetAvailableAudioByteCount();
        if (queued >= reserve) return;
        int32 remaining = reserve + BytesPerSecond / 4 - queued;
        while (remaining > 0) {
            const int32 count = FMath::Min(remaining, pcm.Num() - cursor);
            wave->QueueAudio(pcm.GetData() + cursor, count);
            remaining -= count;
            cursor = (cursor + count) % pcm.Num();
        }
    }

public:
    ~Track() {
        if (auto* output = component.Get()) {
            output->Stop();
            output->DestroyComponent();
        }
    }

    static TArray<uint8> read(const TCHAR* file) {
        const FString path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("DriveAudio"), file);
        TArray<uint8> bytes;
        FWaveModInfo info;
        if (!FFileHelper::LoadFileToArray(bytes, *path) || bytes.Num() < 44 ||
            !info.ReadWaveInfo(bytes.GetData(), bytes.Num(), nullptr, false, nullptr) ||
            *info.pFormatTag != FWaveModInfo::WAVE_INFO_FORMAT_PCM || *info.pChannels != 1 ||
            *info.pSamplesPerSec != SampleRate || *info.pBitsPerSample != 16 ||
            !info.SampleDataStart || !info.SampleDataSize || info.SampleDataSize % sizeof(int16)) {
            UE_LOG(LogTemp, Warning, TEXT("Nightspan audio skipped %s (expected mono PCM16 48 kHz)"), *path);
            return {};
        }
        return TArray<uint8>(info.SampleDataStart, static_cast<int32>(info.SampleDataSize));
    }

    void load(AActor* owner, const TCHAR* file, bool reverberate = true, int32 firstSample = 0) {
        storage = read(file);
        const TConstArrayView<uint8> samples = storage;
        bind(owner, samples.RightChop(firstSample * sizeof(int16)), false, 0, reverberate);
    }

    void bind(AActor* owner, TConstArrayView<uint8> sample, bool spatial, int32 offset, bool reverberate = false) {
        if (sample.IsEmpty()) return;
        pcm = sample;
        cursor = offset;
        auto* output = NewObject<UAudioComponent>(owner);
        output->SetAutoActivate(false);
        output->bAutoDestroy = false;
        output->bStopWhenOwnerDestroyed = true;
        // UE needs the attenuation path for manual reverb sends, even on
        // centered sources such as the engine. Apply distance gain only once.
        output->bAllowSpatialization = spatial || reverberate;
        output->bReverb = reverberate;
        output->bOverrideAttenuation = true;
        auto& settings = output->AttenuationOverrides;
        settings.bSpatialize = spatial;
        settings.bAttenuate = false;
        settings.bEnableReverbSend = reverberate;
        settings.ReverbSendMethod = EReverbSendMethod::Manual;
        settings.ManualReverbSendLevel = 0.f;
        if (spatial) {
            // Cover a 250 ms stall at maximum traffic pitch (1.2 x 1.2).
            reserve = BytesPerSecond * 2 / 5;
            output->SetAbsolute(true, true, true);
        }
        output->SetupAttachment(owner->GetRootComponent());
        output->RegisterComponent();
        component = output;
    }

    void send(float amount) {
        if (auto* output = component.Get()) {
            auto settings = output->AttenuationOverrides;
            settings.ManualReverbSendLevel = amount;
            output->AdjustAttenuation(settings);
        }
    }

    void loop(float volume, float rate, float master, float dt, float lowPass = 18000.f) {
        auto* output = component.Get();
        if (!output) return;
        gain = damp(gain, volume, 50.f, dt);
        const float level = gain * master;
        if (level < .0001f) {
            if (!suspended && output->IsPlaying()) {
                output->SetPaused(true);
                suspended = true;
            }
            return;
        }

        auto* wave = Cast<USoundWaveProcedural>(output->Sound);
        if (!wave) wave = startWave(output, true);
        refill(wave);
        pitch = output->IsPlaying() && !suspended ? damp(pitch, rate, 50.f, dt) : rate;
        output->SetPitchMultiplier(pitch);
        output->SetVolumeMultiplier(level * MixGain);
        if (std::abs(lowPass - cutoff) > 1.f) {
            output->SetLowPassFilterEnabled(lowPass < 18000.f);
            output->SetLowPassFilterFrequency(lowPass);
            cutoff = lowPass;
        }
        if (suspended) output->SetPaused(false);
        suspended = false;
        if (!output->IsPlaying()) output->Play();
    }

    void place(V3 p, float yaw, float tilt) {
        if (auto* output = component.Get())
            output->SetWorldLocationAndRotation(FVector(p.x, p.y, p.z) * 100.,
                                                 FRotator(degrees(tilt), degrees(yaw), 0.));
    }

    // Keep refilling the old source until it is quiet enough to move.
    bool release(float master, float dt) {
        if (auto* output = component.Get(); output && !suspended && output->IsPlaying()) {
            loop(0.f, pitch, master, dt, cutoff);
            if (!suspended) return false;
        }
        gain = 0.f;
        return true;
    }

    void hold(float master, float dt) {
        loop(gain, pitch, master, dt, cutoff);
    }

    void hit(float strength, float level) {
        auto* output = component.Get();
        if (!output) return;
        // A new queue keeps the tail of an earlier collision out of this hit.
        output->Stop();
        auto* wave = startWave(output, false);
        wave->QueueAudio(pcm.GetData(), pcm.Num());
        const float rate = lerp(1.12f, .88f, strength);
        output->SetPitchMultiplier(rate);
        output->SetVolumeMultiplier(level * std::sqrt(strength) * MixGain);
        output->Play();
        output->StopDelayed(wave->Duration / rate);
    }

    void silenceHit() {
        if (auto* output = component.Get(); output && output->IsPlaying())
            output->FadeOut(.04f, 0.f);
    }
};

float waterfront(V2 position) {
    if (waterAt(position)) return 1.f;
    // Probe the authored shoreline, including the island, in expanding rings.
    for (int ring = 1; ring <= 5; ++ring) {
        const float radius = 24.f * ring;
        for (int i = 0; i < 8; ++i)
            if (waterAt(position + dir(i * Tau / 8.f) * radius))
                return 1.f - smooth(0.f, 120.f, radius - 12.f);
    }
    return 0.f;
}

class DriveAudio final : public Audio {
    FAudioDeviceHandle device;
    TStrongObjectPtr<UReverbEffect> tunnel;
    Track engine, idle, v12, moto, electric, reduction, belt, regeneration, shift;
    Track tires, skid, harbor, rain, impact, wind, suspension;
    std::array<float,4> previousTravel{};
    float interior = 0.f, suspensionDelay = 0.f;
    bool moving = false;
    bool shifting = false;
    float master = 0.f, cabin = 0.f, shore = 0.f, lastImpact = 0.f, hitDelay = 0.f;
    bool enabled = false, paused = false;
    Model model = Model::Kestrel;

    // The bank outlives every view. Each component has its own phase and FIFO.
    TArray<uint8> trafficPCM;
    static constexpr int TrafficVoices = 4;
    std::array<Track, TrafficVoices> traffic;
    std::array<int, TrafficVoices> assigned{};
    V3 lastPlayer{};

    void acoustics(float depth) {
        const float amount = sat(depth / 15.f);
        if (amount != interior && device.IsValid()) {
            if (interior == 0.f)
                device->ActivateReverbEffect(tunnel.Get(),tunnel->GetFName(),1.f,1.f,.02f);
            if (amount == 0.f)
                device->DeactivateReverbEffect(tunnel->GetFName());
            for (Track* track : {&engine,&idle,&v12,&moto,&electric,&reduction,&belt,&regeneration,
                                 &shift,&tires,&skid,&impact,&suspension})
                track->send(.35f * amount);
            interior = amount;
        }
    }

    void updateTraffic(const Game& game, float dt, float outside, float cutoff, bool changed) {
        if (trafficPCM.IsEmpty()) return;
        const int limit = game.quality == Quality::Core ? 2 : TrafficVoices;
        if (paused) {
            // Freeze the pass during garage camera movement, including a quick cancel.
            int held = 0;
            for (int i = 0; i < TrafficVoices; ++i)
                if (assigned[i]) traffic[i].hold(++held <= limit ? master : 0.f, dt);
            return;
        }
        const Vehicle& v = game.player;
        const bool cut = changed || len(v.p - lastPlayer) > 6.f + dt * len(v.velocity);
        lastPlayer = v.p;
        const V3 listener = game.camera().p;
        // Traffic retains velocity but no previous pose. Match the lens interpolation time.
        const float lag = clamp(FixedDt - float(game.accumulator), 0.f, FixedDt);
        const auto position = [lag](const TrafficCar& car) { return car.p - car.velocity * lag; };
        std::array<std::pair<float, const TrafficCar*>, TrafficVoices> nearest{};
        for (const TrafficCar& car : game.traffic.cars) {
            const float d2 = len2(position(car) - listener);
            if (d2 >= 80.f * 80.f) continue;
            auto candidate = std::pair{d2, &car};
            for (int i = 0; i < limit && candidate.second; ++i)
                if (!nearest[i].second || candidate.first < nearest[i].first)
                    std::swap(nearest[i], candidate);
        }

        // Only IDs survive the frame. Count fading voices against the cap.
        int occupied = TrafficVoices - std::count(assigned.begin(), assigned.end(), 0);
        for (int i = 0; i < TrafficVoices; ++i) {
            if (!assigned[i]) continue;
            const bool keep = std::any_of(nearest.begin(), nearest.end(), [&](const auto& entry) {
                return entry.second && entry.second->id == assigned[i];
            });
            if (keep && !cut) continue;
            if (traffic[i].release(cut || occupied > limit ? 0.f : master, dt)) {
                assigned[i] = 0;
                --occupied;
            }
        }
        for (const auto& [d2, car] : nearest) {
            if (!car) break;
            auto slot = std::find(assigned.begin(), assigned.end(), car->id);
            if (slot == assigned.end()) {
                if (occupied >= limit) continue;
                slot = std::find(assigned.begin(), assigned.end(), 0);
                *slot = car->id;
                ++occupied;
            }
            Track& voice = traffic[slot - assigned.begin()];
            const V3 p = position(*car);
            const float distance = std::sqrt(d2);
            // Use physical velocities so a camera cut never produces a fly-by.
            const float closing = dot(v.velocity - car->velocity, unit(p - listener));
            const float doppler = clamp(343.f / (343.f - closing), .85f, 1.2f);
            const float rate = lerp(.8f, 1.2f, sat(car->speed / 30.f)) * doppler;
            const float gain = .18f * (5.f / std::max(5.f, distance)) * sat((80.f - distance) / 20.f);
            voice.place(p, car->yaw, car->pitch);
            voice.loop(gain * outside, rate, master, dt, cutoff);
        }
    }

public:
    explicit DriveAudio(AActor* owner) {
        UWorld* world = IsValid(owner) ? owner->GetWorld() : nullptr;
        if (!world || !world->AllowAudioPlayback()) return;
        device = world->GetAudioDevice();
        if (!device.IsValid()) return;
        tunnel.Reset(NewObject<UReverbEffect>());
        tunnel->DecayTime = 1.2f;
        engine.load(owner, TEXT("Engine.wav"));
        idle.load(owner, TEXT("Idle.wav"));
        v12.load(owner, TEXT("V12.wav"));
        moto.load(owner, TEXT("Moto.wav"));
        electric.load(owner, TEXT("Electric.wav"));
        reduction.load(owner, TEXT("Reduction.wav"));
        belt.load(owner, TEXT("Belt.wav"));
        regeneration.load(owner, TEXT("Regeneration.wav"));
        // Cue both hits near zero just before the main attack (48 kHz mono samples).
        shift.load(owner, TEXT("Gearshift.wav"), true, 3743);
        impact.load(owner, TEXT("Impact.wav"), true, 4393);
        tires.load(owner, TEXT("Tires.wav"));
        skid.load(owner, TEXT("Skid.wav"));
        harbor.load(owner, TEXT("Harbor.wav"), false);
        rain.load(owner, TEXT("Rain.wav"), false);
        wind.load(owner, TEXT("Wind.wav"), false);
        suspension.load(owner, TEXT("Suspension.wav"));
        trafficPCM = Track::read(TEXT("Traffic.wav"));
        const int32 stride = trafficPCM.Num() / TrafficVoices / sizeof(int16) * sizeof(int16);
        for (int i = 0; i < TrafficVoices; ++i) traffic[i].bind(owner, trafficPCM, true, i * stride);
        enabled = true;
    }

    ~DriveAudio() override {
        if (device.IsValid() && interior > 0.f) device->DeactivateReverbEffect(tunnel->GetFName());
    }

    void update(const Game& game, float dt) override {
        if (!enabled) return;
        const Vehicle& v = game.player;
        const Spec& s = spec(v.model);
        dt = clamp(dt, 0.f, .25f);
        const bool changed = model != v.model;
        if (paused && game.paused() && master == 0.f && !changed) return;
        const City& city = *game.city;
        const float depth = city.tunnelDepth(v.p, v.road);
        acoustics(depth);
        if (changed || (!paused && game.paused())) {
            impact.silenceHit();
            suspension.silenceHit();
            shift.silenceHit();
            shifting = false;
            moving = false;
            suspensionDelay = 0.f;
            hitDelay = 0.f;
        }
        model = v.model;
        paused = game.paused();
        master = approach(master, paused ? 0.f : 1.f, dt / (paused ? .08f : .15f));
        hitDelay = std::max(0.f, hitDelay - dt);
        if (!paused && !changed && hitDelay == 0.f && v.impact > lastImpact + .025f) {
            impact.hit(sat(v.impact), .58f * master * (1.f - .2f * cabin));
            hitDelay = .1f;
        }
        lastImpact = v.impact;

        const bool enclosed = !s.bike && game.view == View::Cockpit && !game.filtered.lookBack;
        cabin = approach(cabin, enclosed ? 1.f : 0.f, dt / .18f);
        const float outside = 1.f - .5f * cabin;
        const float cutoff = lerp(18000.f, 4000.f, cabin);
        updateTraffic(game, dt, outside, cutoff, changed);
        const float speed = len(v.velocity.xy());
        const float rpm = sat((v.rpm - s.idle) / (s.redline - s.idle));
        const float load = v.shifting() || v.rpm >= s.redline ? 0.f : sat(v.accelDemand);
        const float motor = master * (1.f - .24f * cabin);
        if (shifting && !v.shifting() && !paused && v.shiftTime > 0.f)
            shift.hit(s.bike ? .23f : .8f, (.17f + .14f * load) * motor);
        shifting = !paused && v.shifting();
        const float blend = smooth(0.f, .22f, rpm + .095f * load);
        const float drive = std::sqrt(blend) * (.17f + .23f * load + .07f * rpm);
        const float rate = .62f + 1.3f * rpm;
        const bool hybrid = v.model == Model::Vesper || v.model == Model::P1;
        const bool twelve = v.model == Model::Vesper || v.model == Model::SVJ;
        const float idleRate = s.bike ? 1.28f : hybrid ? 1.08f : 1.f;
        idle.loop(!s.electric && v.rpm > 0.f ? .24f * std::sqrt(1.f - blend) : 0.f,
                  idleRate + .22f * blend, motor, dt);
        const float combustionPitch = v.model == Model::P1 ? 1.07f : v.model == Model::MissionS ? .91f : 1.f;
        engine.loop(!s.bike && !s.electric && !twelve ? drive : 0.f, rate * combustionPitch, motor, dt);
        v12.loop(twelve ? drive * .91f : 0.f, rate * (v.model == Model::SVJ ? 1.09f : 1.f), motor, dt);
        moto.loop(v.model == Model::Kite ? drive : 0.f, rate, motor, dt);
        const float turning = smooth(0.f, .085f, rpm);
        const float whine = turning * (.18f + .34f * load + .06f * rpm);
        const float tone = v.model == Model::Halcyon ? 1.06f : s.bike ? .89f : 1.f;
        const float traction = s.electric ? 1.f - .85f * v.regeneration : hybrid ? .25f * load : 0.f;
        electric.loop(whine * traction * (v.model == Model::Alba ? .48f : 1.f),
                      tone * (.55f + 1.31f * rpm), motor, dt);
        const float mesh = v.model == Model::Alba ? .45f : s.bike ? .21f : .14f;
        reduction.loop(s.electric ? mesh * turning * (.46f + .54f * load) : 0.f,
                       tone * (.63f + 1.05f * rpm), motor, dt);
        belt.loop(v.model == Model::Wraith ? turning * (.04f + .07f * load) : 0.f,
                  .56f + .88f * rpm, motor, dt);
        // The tire model excludes friction brakes, handbrake lock and unladen wheels.
        regeneration.loop(v.regeneration * turning * (hybrid ? .1f : .22f),
                          tone * (.57f + .97f * rpm), motor, dt);

        float weight = 0.f, scrub = 0.f, compression = 0.f;
        for (std::size_t i = 0; i < v.wheels.size(); ++i) {
            const Wheel& wheel = v.wheels[i];
            const float before = std::exchange(previousTravel[i], wheel.travel);
            if (!wheel.contact || wheel.load <= 0.f) continue;
            if (wheel.travel > .055f || before < -.020f)
                compression = std::max(compression, (wheel.travel - before) / std::max(dt, FixedDt));
            const float share = wheel.load / (s.mass * Gravity);
            const float slip = std::hypot(wheel.slip, wheel.slide) * std::max(1.f, speed);
            const float slide = sat((slip - .4f) / 3.6f);
            weight += share;
            scrub += share * slide * slide;
        }
        // The rear axle and the return from the curb belong to the same hit.
        suspensionDelay = std::max(0.f,suspensionDelay - dt);
        const bool atSpeed = !paused && !changed && speed > 6.f;
        if (moving && atSpeed && suspensionDelay == 0.f && v.impact <= .025f && compression > .85f) {
            suspension.hit(sat((compression - .4f) / 1.6f), .22f * master * (1.f - .2f * cabin));
            suspensionDelay = 1.2f;
        }
        moving = atSpeed;
        const float contact = std::sqrt(sat(weight));
        const float slide = std::max(std::sqrt(sat(scrub)), v.skid * contact);
        const float roll = sat((speed - 1.f) / 24.f) * contact;
        const float pace = sat(speed / 55.f);
        // Retain the response around town, then carry the rush through sixth gear.
        const float fast = sat((speed - 45.f) / 75.f);
        // The tire recording includes spray. Keep the tread audible as the road dries.
        float rainExposure = depth > 0.f ? 0.f : 1.f;
        if (depth == 0.f && (game.weather.wet > 0.f || game.weather.rain > 0.f)) {
            const Hit hit = city.sample(v.p, v.road);
            if (hit.valid() && hit.distance <= hit.halfWidth && std::abs(v.p.z - hit.groundZ) < 1.f)
                rainExposure = city.rainExposure(city.roads[hit.road], hit.s);
        }
        const float wet = game.weather.wet * rainExposure;
        const float tread = (.22f + .14f * pace) * roll * outside * lerp(.7f, 1.f, wet);
        const float tireCutoff = lerp(lerp(2200.f, 1500.f, cabin), cutoff, wet);
        tires.loop(tread, .73f + .56f * pace + .24f * fast, master, dt, tireCutoff);
        skid.loop(.31f * slide * (1.f - .28f * cabin), .86f + .2f * pace + .09f * slide, master, dt);

        const Deck deck = std::size_t(v.road) < city.roads.size() ? city.roads[v.road].deck : Deck::Ground;
        const bool bridge = deck == Deck::HighBridge || deck == Deck::LowBridge;
        const float exposure = bridge ? 1.4f : lerp(1.f, .25f, interior);
        const float rush = lerp(.115f,.13f,fast) * smooth(5.f,45.f,speed) * outside * (s.bike ? 1.58f : 1.f);
        wind.loop(rush * (bridge ? 1.41f : 1.f), .84f + .32f * pace + .20f * fast, master, dt, cutoff);
        const float rainfall = rainExposure * std::sqrt(game.weather.rain);
        rain.loop(.14f * rainfall * outside, 1.f, master, dt, cutoff);
        shore = damp(shore, waterfront(v.p.xy()), 5.f, dt);
        harbor.loop((.035f + .11f * shore) * exposure * outside, 1.f, master, dt, cutoff);
    }
};
} // namespace

TUniquePtr<Audio> createAudio(AActor* owner) {
    return MakeUnique<DriveAudio>(owner);
}
} // namespace night::host

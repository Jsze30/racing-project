#include "Host/NSPresentation.h"

#include "Audio.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"

namespace night::host {
namespace {
constexpr int32 SampleRate = 48000;
constexpr int32 BytesPerSecond = SampleRate * sizeof(int16);

// The actor owns the component, which in turn keeps its current wave alive.
// Only the engine's procedural FIFO crosses the audio thread boundary.
class Track {
    TWeakObjectPtr<UAudioComponent> component;
    TArray<uint8> pcm;
    int32 cursor = 0;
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
        // Even at double pitch, leave 125 ms for a slow display frame.
        const int32 queued = wave->GetAvailableAudioByteCount();
        if (queued >= BytesPerSecond / 4) return;
        int32 remaining = BytesPerSecond / 2 - queued;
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

    void load(AActor* owner, const TCHAR* file) {
        const FString path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("DriveAudio"), file);
        TArray<uint8> bytes;
        FWaveModInfo info;
        if (!FFileHelper::LoadFileToArray(bytes, *path) || bytes.Num() < 44 ||
            !info.ReadWaveInfo(bytes.GetData(), bytes.Num(), nullptr, false, nullptr) ||
            *info.pFormatTag != FWaveModInfo::WAVE_INFO_FORMAT_PCM || *info.pChannels != 1 ||
            *info.pSamplesPerSec != SampleRate || *info.pBitsPerSample != 16 ||
            !info.SampleDataStart || !info.SampleDataSize || info.SampleDataSize % sizeof(int16)) {
            UE_LOG(LogTemp, Warning, TEXT("Nightspan audio skipped %s (expected mono PCM16 48 kHz)"), *path);
            return;
        }
        pcm.Append(info.SampleDataStart, static_cast<int32>(info.SampleDataSize));
        auto* output = NewObject<UAudioComponent>(owner);
        output->SetAutoActivate(false);
        output->bAutoDestroy = false;
        output->bStopWhenOwnerDestroyed = true;
        output->bAllowSpatialization = false;
        output->SetupAttachment(owner->GetRootComponent());
        output->RegisterComponent();
        component = output;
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
        output->SetVolumeMultiplier(level);
        if (std::abs(lowPass - cutoff) > 1.f) {
            output->SetLowPassFilterEnabled(lowPass < 18000.f);
            output->SetLowPassFilterFrequency(lowPass);
            cutoff = lowPass;
        }
        if (suspended) output->SetPaused(false);
        suspended = false;
        if (!output->IsPlaying()) output->Play();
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
        output->SetVolumeMultiplier(level * std::sqrt(strength));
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
    Track engine, idle, v12, moto, electric, tires, skid, harbor, impact;
    float master = 0.f, cabin = 0.f, shore = 0.f, lastImpact = 0.f, hitDelay = 0.f;
    bool enabled = false, paused = false;
    Model model = Model::Kestrel;

public:
    explicit DriveAudio(AActor* owner) {
        UWorld* world = IsValid(owner) ? owner->GetWorld() : nullptr;
        if (!world || !world->AllowAudioPlayback() || !world->GetAudioDeviceRaw()) return;
        engine.load(owner, TEXT("Engine.wav"));
        idle.load(owner, TEXT("Idle.wav"));
        v12.load(owner, TEXT("V12.wav"));
        moto.load(owner, TEXT("Moto.wav"));
        electric.load(owner, TEXT("Electric.wav"));
        tires.load(owner, TEXT("Tires.wav"));
        skid.load(owner, TEXT("Skid.wav"));
        harbor.load(owner, TEXT("Harbor.wav"));
        impact.load(owner, TEXT("Impact.wav"));
        enabled = true;
    }

    void update(const Game& game, float dt) override {
        if (!enabled) return;
        const Vehicle& v = game.player;
        const Spec& s = spec(v.model);
        dt = clamp(dt, 0.f, .25f);
        const bool changed = model != v.model;
        if (paused && game.paused() && master == 0.f && !changed) return;
        if (changed || (!paused && game.paused())) {
            impact.silenceHit();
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
        const float speed = len(v.velocity.xy());
        const float rpm = sat((v.rpm - s.idle) / (s.redline - s.idle));
        // The shift timer includes a 350 ms hold after the torque cut.
        const float load = v.shiftTime > .35f || v.rpm >= s.redline ? 0.f : sat(v.accelDemand);
        const float motor = master * (1.f - .24f * cabin);
        const float blend = smooth(0.f, .22f, rpm + .095f * load);
        const float drive = std::sqrt(blend) * (.17f + .23f * load + .07f * rpm);
        const float rate = .62f + 1.3f * rpm;
        const bool hybrid = v.model == Model::Vesper;
        const float idleRate = s.bike ? 1.28f : hybrid ? 1.08f : 1.f;
        idle.loop(!s.electric && v.rpm > 0.f ? .24f * std::sqrt(1.f - blend) : 0.f,
                  idleRate + .22f * blend, motor, dt);
        engine.loop(v.model == Model::Kestrel ? drive : 0.f, rate, motor, dt);
        v12.loop(hybrid ? drive * .91f : 0.f, rate, motor, dt);
        moto.loop(v.model == Model::Kite ? drive : 0.f, rate, motor, dt);
        const float whine = smooth(0.f, .1f, rpm) * (.11f + .20f * load + .05f * rpm);
        const float tone = v.model == Model::Halcyon ? 1.06f : s.bike ? .89f : 1.f;
        electric.loop(s.electric ? whine : hybrid ? whine * .32f * load : 0.f,
                      tone * (.55f + 1.31f * rpm), motor, dt);

        float weight = 0.f, scrub = 0.f;
        for (const Wheel& wheel : v.wheels) {
            if (!wheel.contact || wheel.load <= 0.f) continue;
            const float share = wheel.load / (s.mass * Gravity);
            const float slip = std::hypot(wheel.slip, wheel.slide) * std::max(1.f, speed);
            const float slide = sat((slip - .4f) / 3.6f);
            weight += share;
            scrub += share * slide * slide;
        }
        const float contact = std::sqrt(sat(weight));
        const float slide = std::max(std::sqrt(sat(scrub)), v.skid * contact);
        const float roll = sat((speed - 1.f) / 24.f) * contact;
        const float pace = sat(speed / 55.f);
        tires.loop((.12f + .08f * pace) * roll * outside, .73f + .56f * pace, master, dt, cutoff);
        skid.loop(.31f * slide * (1.f - .28f * cabin), .86f + .2f * pace + .09f * slide, master, dt);

        Deck deck = Deck::Ground;
        if (game.city && v.road >= 0 && v.road < static_cast<int>(game.city->roads.size()))
            deck = game.city->roads[v.road].deck;
        const bool bridge = deck == Deck::HighBridge || deck == Deck::LowBridge;
        const float exposure = deck == Deck::Tunnel ? .25f : bridge ? 1.4f : 1.f;
        shore = damp(shore, waterfront(v.p.xy()), 5.f, dt);
        harbor.loop((.035f + .11f * shore) * exposure * outside, 1.f, master, dt, cutoff);
    }
};
} // namespace

TUniquePtr<Audio> createAudio(AActor* owner) {
    return MakeUnique<DriveAudio>(owner);
}
} // namespace night::host

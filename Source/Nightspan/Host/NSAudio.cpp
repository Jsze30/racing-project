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
    Track idle, rumble, intake, eight, boost, flatSix, lug, v12, moto, race;
    Track pulse, flux, reduction, belt, regeneration, shift, blip, overrun, bypass;
    Track tap, chassis, crunch, wreck, glassBreak, post, jet, fire, scrape, flat, blowout;
    Track tires, skid, harbor, rain, wind, suspension;
    double lastBreak=-1;
    int lastFlatCount=0;
    float lastCrashAge=1.f, lastPulse=0.f;
    std::array<float,4> previousTravel{};
    float interior = 0.f, suspensionDelay = 0.f;
    bool moving = false;
    bool shifting = false;
    float master = 0.f, cabin = 0.f, shore = 0.f;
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
            for (Track* track : {&idle,&rumble,&intake,&eight,&boost,&flatSix,&lug,&v12,&moto,&race,
                                 &pulse,&flux,&reduction,&belt,&regeneration,&shift,&blip,&overrun,&bypass,
                                 &tap,&chassis,&crunch,&wreck,&glassBreak,&post,&jet,&fire,&scrape,&flat,
                                 &blowout,&tires,&skid,&suspension})
                track->send(.35f * amount);
            interior = amount;
        }
    }

    void impacts(const Game& game, float dt, float speed, float cutoff, bool changed) {
        const Vehicle& v=game.player;
        const float level=master*(1.f-.24f*cabin);
        const bool live=!paused && !changed;
        const bool strike=v.crashAge < lastCrashAge && v.crashAge < .15f;
        lastCrashAge=v.crashAge;
        if (live && strike) {
            // Delta-v is the speed actually lost along the normal. Sliding
            // along a wall at speed produces a grind, not a frontal wreck.
            const float dv=v.crashSpeed;
            const float energy=smooth(.45f,11.f,dv);
            const float severe=smooth(7.f,19.f,dv);
            if (dv<4.f) tap.hit(smooth(.35f,3.f,dv),.46f*level);
            if (dv>1.f) chassis.hit(smooth(.7f,9.f,dv),.47f*level);
            if (dv>2.1f) crunch.hit(energy,(.57f-.35f*severe)*level);
            if (dv>7.f) wreck.hit(severe,.79f*level);
            if (dv>9.f && v.damage.revision && !spec(v.model).bike)
                glassBreak.hit(smooth(9.f,23.f,dv),.33f*level);
        }
        int flatCount=0;
        for (int i=0;i<4;++i) if (v.damage.failed(i)) ++flatCount;
        if (live && flatCount>lastFlatCount) blowout.hit(1.f,.44f*level);
        lastFlatCount=flatCount;
        flat.loop(flatCount ? .31f*smooth(.5f,6.f,speed) : 0.f,
                  clamp(speed/12.5f,.51f,1.92f),level,dt,cutoff);
        const float rub=v.scrapeSpeed;
        scrape.loop(.41f*smooth(1.f,19.f,rub),.65f+.63f*sat(rub/35.f),level,dt,cutoff);
        fire.loop(.52f*smooth(.68f,1.f,v.damage.heat),1.f,level,dt,cutoff);

        float spray=0;
        for (const Breakage& prop:game.traffic.broken) {
            const float distance=len(prop.source.base-v.p);
            if (distance>35.f) continue;
            const float near=1.f-smooth(4.f,35.f,distance);
            const double brokenAt=game.seconds-prop.age;
            if (live && prop.age<.12f && brokenAt>lastBreak+.035) {
                post.hit(smooth(1.f,20.f,prop.speed),.52f*near*level);
                lastBreak=brokenAt;
            }
            if (prop.source.fixture==Fixture::Hydrant)
                spray=std::max(spray,near*(1.f-smooth(11.f,15.f,prop.age)));
        }
        jet.loop(.29f*spray,1.f,level,dt,cutoff);
    }

    void drivetrain(const Vehicle& v, const Spec& s, float dt, bool changed) {
        const float rpm=sat((v.rpm-s.idle)/(s.redline-s.idle));
        const float load=v.shifting() || v.rpm>=s.redline ? 0.f : sat(v.accelDemand);
        const float motor=master*(1.f-.14f*cabin);
        const float muffler=lerp(18000.f,3600.f,cabin);
        const bool twelve=v.model==Model::Vesper || v.model==Model::SVJ;
        const bool p1=v.model==Model::P1;
        const bool boxer=v.model==Model::MissionS;
        const bool v8=p1 || v.model==Model::Kestrel;
        const bool bike=v.model==Model::Kite;
        const bool combustion=!s.electric && v.rpm>0.f;
        const float running=combustion ? 1.f : 0.f;
        const float rise=smooth(.015f,.26f,rpm+.092f*load);
        const float full=smooth(.31f,.71f,rpm);
        const float demand=running*(.19f+.105f*rpm+.255f*load);
        const float voice=demand*std::sqrt(rise);
        const auto ratio=[&](float anchor) {return clamp(v.rpm/anchor,.52f,1.94f);};
        // Use separate low orders and intake pulses under the exhaust note.
        // Keep the low layer audible across a gear change and on overrun.
        const float pitch=bike ? 1.19f : twelve ? 1.04f : boxer ? .87f : p1 ? .97f : .92f;
        idle.loop(running*.265f*std::sqrt(1.f-rise),pitch*(.91f+.32f*rise),motor,dt,muffler);
        rumble.loop(running*(.165f+.18f*load+.037f*full)*(bike ? .68f : 1.f),
                    pitch*(.75f+.96f*rpm),motor,dt,1650.f);
        intake.loop(running*(bike ? .7f : 1.f)*(.05f+.23f*load+.066f*rise),
                    pitch*(.62f+1.13f*rpm),motor,dt,muffler);
        eight.loop(v8 ? voice*(p1 ? 1.f-.7f*full : .91f) : 0.f,
                   ratio(p1 ? 3930.f : 4150.f),motor,dt,muffler);
        boost.loop(p1 ? voice*.84f*std::sqrt(full) : 0.f,ratio(5990),motor,dt,muffler);
        flatSix.loop(boxer ? voice*.94f : 0.f,ratio(4390),motor,dt,muffler);
        const bool svj=v.model==Model::SVJ;
        lug.loop(twelve ? voice*(.73f-.53f*full) : 0.f,ratio(svj ? 3540 : 3840),motor,dt,muffler);
        v12.loop(twelve ? voice*(.47f+.4f*full) : 0.f,ratio(svj ? 4170 : 4750),motor,dt,muffler);
        moto.loop(bike ? voice*(.8f-.51f*full) : 0.f,ratio(8100),motor,dt,muffler);
        race.loop(bike ? voice*.93f*std::sqrt(full) : 0.f,ratio(11850),motor,dt,muffler);

        const float turning=smooth(0.f,.066f,rpm);
        const float traction=s.electric ? turning*(1.f-.74f*v.regeneration) :
                             (p1 || v.model==Model::Vesper) ? .13f*load : 0.f;
        const bool wraith=v.model==Model::Wraith;
        const bool alba=v.model==Model::Alba;
        const float tone=wraith ? 1.18f : alba ? .82f : 1.f;
        const float torque=traction*(.44f+.56f*load);
        pulse.loop((wraith ? .36f : alba ? .41f : .48f)*torque,
                   tone*(.7f+.95f*rpm),motor,dt,3100.f);
        reduction.loop((wraith ? .23f : alba ? .41f : .34f)*torque,
                       tone*(.63f+1.02f*rpm),motor,dt,muffler);
        flux.loop((wraith ? .125f : .065f)*torque,tone*(.56f+.95f*rpm),motor,dt,muffler);
        belt.loop(wraith ? turning*(.07f+.09f*load) : 0.f,.56f+.88f*rpm,motor,dt,muffler);
        regeneration.loop(v.regeneration*turning*(s.electric ? .16f : .06f),
                          tone*(.57f+.97f*rpm),motor,dt,muffler);
        if (!paused && !changed) {
            if (shifting && !v.shifting() && v.shiftTime>0)
                shift.hit(s.bike ? .23f : .8f,(.17f+.14f*load)*motor);
            if (v.exhaustPulse > lastPulse+.13f) {
                if (load<.33f && !v.shifting()) overrun.hit(v.exhaustPulse,.31f*motor);
                else blip.hit(v.exhaustPulse,.26f*motor);
                if (p1 || v.model==Model::Kestrel) bypass.hit(v.exhaustPulse,(p1 ? .23f : .11f)*motor);
            }
        }
        lastPulse=v.exhaustPulse;
        shifting=!paused && v.shifting();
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
        idle.load(owner, TEXT("EightIdle.wav"));
        rumble.load(owner, TEXT("Rumble.wav"));
        intake.load(owner, TEXT("Intake.wav"));
        eight.load(owner, TEXT("Eight.wav"));
        boost.load(owner, TEXT("Turbo.wav"));
        flatSix.load(owner, TEXT("Boxer.wav"));
        lug.load(owner, TEXT("Lug.wav"));
        v12.load(owner, TEXT("Twelve.wav"));
        moto.load(owner, TEXT("Moto.wav"));
        race.load(owner, TEXT("RaceBike.wav"));
        pulse.load(owner, TEXT("Pulse.wav"));
        flux.load(owner, TEXT("Flux.wav"));
        reduction.load(owner, TEXT("Reduction.wav"));
        belt.load(owner, TEXT("Belt.wav"));
        regeneration.load(owner, TEXT("Regeneration.wav"));
        blip.load(owner, TEXT("Blip.wav"));
        overrun.load(owner, TEXT("Overrun.wav"));
        bypass.load(owner, TEXT("Bypass.wav"));
        tap.load(owner, TEXT("Tap.wav"));
        chassis.load(owner, TEXT("Chassis.wav"));
        crunch.load(owner, TEXT("Crunch.wav"));
        wreck.load(owner, TEXT("Wreck.wav"));
        glassBreak.load(owner, TEXT("Glass.wav"));
        post.load(owner, TEXT("Break.wav"));
        jet.load(owner, TEXT("Jet.wav"));
        fire.load(owner, TEXT("Fire.wav"));
        scrape.load(owner, TEXT("Scrape.wav"));
        blowout.load(owner, TEXT("Blowout.wav"));
        flat.load(owner, TEXT("Flat.wav"));
        shift.load(owner, TEXT("Gearshift.wav"), true, 3743);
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
            for (Track* track : {&tap,&chassis,&crunch,&wreck,&post,&glassBreak,&blowout,
                                 &suspension,&shift,&blip,&overrun,&bypass})
                track->silenceHit();
            shifting = false;
            moving = false;
            suspensionDelay = 0.f;
        }
        model = v.model;
        paused = game.paused();
        master = approach(master, paused ? 0.f : 1.f, dt / (paused ? .08f : .15f));
        const bool enclosed = !s.bike && game.view == View::Cockpit && !game.filtered.lookBack;
        cabin = approach(cabin, enclosed ? 1.f : 0.f, dt / .18f);
        const float outside = 1.f - .5f * cabin;
        const float cutoff = lerp(18000.f, 4000.f, cabin);
        updateTraffic(game, dt, outside, cutoff, changed);
        const float speed = len(v.velocity.xy());
        impacts(game, dt, speed, cutoff, changed);
        drivetrain(v, s, dt, changed);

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

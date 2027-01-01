#include "Host/NSPresentation.h"
#include "Host/NSSynth.h"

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
#include <limits>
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

    void filter(UAudioComponent* output, float lowPass) {
        if (std::abs(lowPass - cutoff) <= 1.f) return;
        output->SetLowPassFilterEnabled(lowPass < 18000.f);
        output->SetLowPassFilterFrequency(lowPass);
        cutoff = lowPass;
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

    static TConstArrayView<uint8> samples(const synth::Sound& sound) {
        return TConstArrayView<uint8>(reinterpret_cast<const uint8*>(sound.data()), int32(sound.size() * sizeof(int16)));
    }

    void make(AActor* owner, const synth::Sound& sound, bool spatial = false) {
        storage = TArray<uint8>(samples(sound));
        bind(owner, storage, spatial, 0);
    }

    // Another sound for a voice that release() has let go.
    void remake(const synth::Sound& sound) {
        TArray<uint8> fresh(samples(sound));
        source(fresh, 0);
        storage = MoveTemp(fresh);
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
        if (spatial) output->SetAbsolute(true, true, true);
        output->SetupAttachment(owner->GetRootComponent());
        output->RegisterComponent();
        component = output;
    }

    static inline float loudness = 1.f; // The player's own level for the whole game.

    TConstArrayView<uint8> samples() const { return pcm; }

    // Release the voice before changing its recording.
    void source(TConstArrayView<uint8> sample, int32 offset) {
        if (sample.IsEmpty() || sample.GetData() == pcm.GetData()) return;
        if (auto* output = component.Get()) {
            output->Stop();
            output->SetSound(nullptr);
        }
        pcm = sample;
        cursor = offset;
        suspended = false;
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
        const float level = gain * master * loudness;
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
        filter(output, lowPass);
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

    void hit(float strength, float level, float tune = 1.f, float lowPass = 18000.f) {
        auto* output = component.Get();
        if (!output) return;
        // A new queue keeps the tail of an earlier collision out of this hit.
        output->Stop();
        auto* wave = startWave(output, false);
        wave->QueueAudio(pcm.GetData(), pcm.Num());
        const float rate = lerp(1.12f, .88f, strength) * tune;
        output->SetPitchMultiplier(rate);
        output->SetVolumeMultiplier(level * loudness * std::sqrt(strength) * MixGain);
        filter(output, lowPass);
        output->Play();
        output->StopDelayed(wave->Duration / rate);
    }

    void silenceHit() {
        if (auto* output = component.Get(); output && output->IsPlaying())
            output->FadeOut(.04f, 0.f);
    }
};

// Circuit opponents follow the course without a drivetrain. Infer their
// revs from road speed, with a gap between shifts so a gear never hunts.
float courseRevs(const Vehicle& car, int& gear) {
    const Spec& s = spec(car.model);
    const float shaft = len(car.velocity.xy()) * s.finalDrive * 60.f / Tau *
                        lerp(1.f / s.rearRadius, 1.f / s.frontRadius, s.driveFront);
    if (s.cvt()) {
        const float demand = lerp(.28f,.92f,sat(car.accelDemand));
        return clamp(std::min(shaft*s.ratios.front(),s.redline*demand),s.idle,s.redline);
    }
    while (gear + 1 < int(s.ratios.size()) && s.ratios[gear + 1] > 0.f &&
           shaft * s.ratios[gear] > .95f * s.redline) ++gear;
    while (gear > 0 && shaft * s.ratios[gear - 1] < .78f * s.redline) --gear;
    return clamp(shaft * s.ratios[gear], s.idle, s.redline);
}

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
    Track torqueBed, ten, six, twin, four, straight, induction;
    Track headers, growl, field, grid, go;
    Track pulse, flux, reduction, belt, regeneration, shift, blip, overrun, bypass;
    // A single pair of player voices. Rivals can read the same immutable samples at another pitch.
    std::array<synth::RoadEngine, int(Model::Headland) - int(Model::Civic) + 1> engines{};
    Track lowEngine, highEngine;
    float ignition = 0.f;
    Track tap, chassis, crunch, wreck, glassBreak, post, jet, fire, scrape, flat, blowout;
    Track tires, skid, harbor, rain, wind, suspension;
    // The loudest plane in earshot. Keep a nearby friend's rotors audible over runway traffic.
    Track roar, thunder;
    Track blades, motors, opposing, distantRotor, distantDrive;
    int rotorSeat = -1;
    // At ten rounds a second the longest cannon report needs four voices.
    std::array<std::array<Track, 4>, skyport::KindNames.size() / skyport::ClassesPerFamily> shots;
    std::array<Track, 4> incoming;
    std::array<std::uint32_t, Race::Field - 1> remoteShots{};
    std::size_t nextIncoming = 0;
    Track hitMarker, disableMarker;
    std::uint32_t lastShot = 0, lastHit = 0;
    double shotTime = -1, incomingTime = -1;
    Track turbine, fanOne, fanTwo, slipstream, runway, touchdown, planeCrash, airscrew, barrier, howl, buffet, wheelsDown;
    Track signature; // Exhaust, burner, buzz-saw or drive, whichever tells the plane's engine from others.
    skyport::Craft voiced = skyport::Craft::Manta; // The plane these two are made for.
    Mode riding = Mode::Road;
    bool flying = false, crashed = false, afloat = false;
    float shaftSpeed = 0.f, flame = 0.f, airborneTime = 0.f, sinkRate = 0.f, lastBoom = 60.f, lastStow = 0.f, rolling = 0.f;
    float soaking = 0.f, lastSlam = 0.f, lastKnock = 0.f; // Spray still coming down, and the last blows from the water and from anything harder.
    Track shutter; // The door of the nearest garage.
    std::array<float, Garages.size()> doors{};
    Track nitro, compressor, inverter, gust;
    Track ahead, behind, finalLap, launch, triumph;
    float flow = 0.f, surge = 0.f; // Pressure leads the slower change in shaft speed.
    std::array<int, Moment::Count> toned{}; // How many of each moment have had their tone.
    int called = 0; // The friend's call that has had one.
    int loudest = -1;
    double lastBreak=-1, lastCrash=-1, lastExplosion=-1, lastThump=-1;
    // Passing crashes and explosions, heard from where they happen.
    std::array<Track, 3> others;
    int nextOther=0;
    int lastFlatCount=0;
    float lastCrashAge=1.f, lastPulse=0.f, lastWater=0.f;
    std::array<float,4> previousTravel{};
    float interior = 0.f, suspensionDelay = 0.f;
    bool moving = false;
    bool shifting = false;
    float master = 0.f, cabin = 0.f, shore = 0.f;
    bool enabled = false, paused = false;
    Model model = Model::Kestrel;

    // The bank outlives every view. Each component has its own phase and FIFO.
    // Race opponents share these voices under negative IDs.
    TArray<uint8> trafficPCM;
    static constexpr int TrafficVoices = 4;
    std::array<Track, TrafficVoices> traffic;
    std::array<int, TrafficVoices> assigned{}, gears{};
    double raceStart = std::numeric_limits<double>::lowest();
    int countdown = 0;
    int released = 0, caught = 0; // Opponents sent off and caught in a chase.
    bool ended = false; // Finish tone of the running event.
    V3 lastPlayer{};

    auto roadLoops() {
        return std::array{&idle,&rumble,&intake,&eight,&boost,&flatSix,&lug,&v12,&moto,&race,
                          &torqueBed,&ten,&six,&twin,&four,&straight,&induction,&headers,&growl,&field,
                          &pulse,&flux,&reduction,&belt,&regeneration,&lowEngine,&highEngine,
                          &jet,&fire,&scrape,&flat,&tires,&skid};
    }

    void acoustics(float depth) {
        const float amount = sat(depth / 15.f);
        if (amount != interior && device.IsValid()) {
            if (interior == 0.f)
                device->ActivateReverbEffect(tunnel.Get(),tunnel->GetFName(),1.f,1.f,.02f);
            if (amount == 0.f)
                device->DeactivateReverbEffect(tunnel->GetFName());
            for (Track* track : roadLoops()) track->send(.35f * amount);
            for (Track* track : {&shift,&blip,&overrun,&bypass,&tap,&chassis,&crunch,&wreck,
                                 &glassBreak,&post,&blowout,&suspension})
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
            const float severe=smooth(8.f,20.f,dv);
            // No two crashes sound the same.
            const auto tune=[] {return FMath::FRandRange(.93f,1.07f);};
            if (dv<4.f) tap.hit(smooth(.35f,3.6f,dv),.42f*level,tune());
            if (dv>1.4f) chassis.hit(smooth(1.f,10.f,dv),.50f*level,tune());
            if (dv>3.4f) crunch.hit(smooth(2.6f,13.f,dv),(.57f-.30f*severe)*level,tune());
            if (dv>8.f) wreck.hit(severe,.84f*level,tune());
            for (const auto& burst:v.damage.bursts)
                if (burst.age<.15f && (burst.head || burst.stop || burst.window))
                    glassBreak.hit(smooth(burst.window ? 0.f : 3.f,20.f,burst.force),.36f*level,tune());
            lastCrash=game.seconds-v.crashAge;
        }
        const V3 listener=game.camera().p;
        const auto at=[&](const Track& sound,V3 p) -> Track& {
            Track& voice=others[nextOther++%others.size()];
            voice.source(sound.samples(),0);
            voice.place(p,0,0);
            return voice;
        };
        // A body against sheet metal: dull, without a ring.
        if (const auto& thump=game.people.thump; thump.time!=lastThump) {
            lastThump=thump.time;
            if (live && game.seconds-thump.time<.2 && len(thump.at-listener)<90.f) {
                const float hard=smooth(1.f,16.f,thump.speed);
                at(suspension,thump.at).hit(.35f+.65f*hard,(.30f+.45f*hard)*level,FMath::FRandRange(.56f,.66f));
                if (hard>.25f) at(chassis,thump.at).hit(hard,.28f*level,FMath::FRandRange(.50f,.58f));
            }
        }
        const Damage::Burst* explosion=nullptr;
        float nearest=420.f;
        const auto overhear=[&](const Damage& damage) {
            for (const auto& burst:damage.bursts) {
                if (burst.age>=.13f) continue;
                const double when=game.seconds-burst.age;
                const float distance=len(burst.at-listener);
                if (burst.explosion) {
                    if (when>lastExplosion+.05 && distance<nearest) {
                        explosion=&burst;
                        nearest=distance;
                    }
                    continue;
                }
                // Both cars of one crash, and one with the player, count once.
                if (&damage==&v.damage || !live || burst.age>=.12f || when<=lastCrash+.035 || distance>130.f) continue;
                lastCrash=when;
                Track& voice=at(burst.force>9.f ? wreck : burst.force>4.f ? crunch : chassis,burst.at);
                voice.hit(smooth(1.5f,15.f,burst.force),.74f*(6.f/std::max(6.f,distance))*sat((130.f-distance)/40.f)*level,
                          FMath::FRandRange(.88f,1.08f));
            }
        };
        overhear(v.damage);
        for (const TrafficCar& car:game.traffic.cars) overhear(car.damage);
        for (std::size_t i=0;i<game.race.opponents();++i)
            if (game.race.rivals[i].here) overhear(game.race.rivals[i].car.damage);
        // A sharp crack over a low thump, of which only a dull one is left far away. When a row goes up together,
        // use just the nearest pair of voices, even across a slow frame.
        if (explosion) {
            lastExplosion=game.seconds;
            if (live && game.screen==Screen::Drive && !game.setup() && !game.loading) {
                const float far=smooth(20.f,200.f,nearest),gain=level*std::pow(12.f/std::max(12.f,nearest),.75f)*smooth(420.f,260.f,nearest);
                at(planeCrash,explosion->at).hit(1.f,.95f*gain,lerp(.80f,.46f,far));
                if (far<.7f) at(blowout,explosion->at).hit(1.f,.34f*gain*(1-far/.7f),1.02f);
            }
        }
        int flatCount=0;
        for (int i=0;i<4;++i) if (v.damage.failed(i)) ++flatCount;
        if (live && flatCount>lastFlatCount) blowout.hit(1.f,.44f*level);
        lastFlatCount=flatCount;
        flat.loop(flatCount ? .31f*smooth(.5f,6.f,speed) : 0.f,
                  clamp(speed/12.5f,.51f,1.92f),level,dt,cutoff);
        // A bumper on its last clips scrapes along as well, and so does the disc where a wheel was.
        float rub=v.scrapeSpeed;
        for (int part=Damage::Nose;part<Damage::Parts;++part)
            if (part<Damage::Corner ? v.damage.loose[part].hang!=0 && !v.damage.detached(part) : v.damage.detached(part))
                rub=std::max(rub,(part<Damage::Corner ? .5f : .8f)*std::min(speed,16.f));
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
        // Into the harbor: the floor slaps the water, then what was thrown up rains down.
        const bool sinking=v.waterTime>=0;
        if (live && sinking && lastWater<0 && v.waterTime<.2f) {
            chassis.hit(1.f,.62f*level);
            post.hit(1.f,.40f*level);
        }
        lastWater=v.waterTime;
        if (sinking) spray=std::max(spray,2.6f*smooth(2.4f,.5f,v.waterTime));
        jet.loop(.29f*spray,sinking ? .62f : 1.f,level,dt,cutoff);
    }

    // Tones for what has happened on the road since the last picture. The engine stays in front of them.
    void moments(const Game& game, bool crossed) {
        const auto fresh=[&](Moment::Kind kind) {return game.moments[kind].count>toned[kind];};
        if (crossed && game.triumph()) triumph.hit(.5f,1.1f);
        else if (crossed) go.hit(.45f,.7f);
        else if (game.race.craft && fresh(Moment::Split)) behind.hit(.5f,1.f); // Ring passed. Road splits are visual only.
        if (fresh(Moment::FinalLap)) finalLap.hit(.5f,1.f);
        for (int i=0;i<Moment::Count;++i) toned[i]=game.moments[i].count;
        const auto call=game.invitation();
        const int asks=call && !call->joined && call->wait>0 ? call->seat+1 : 0;
        if (asks && asks!=called) ahead.hit(.5f,1.f);
        called=asks;
    }

    // Share the closest existing mix and its pitch adjustment with passing rivals.
    static std::pair<Model, float> voicing(Model id) {
        switch (id) {
        case Model::Chiron:      return {Model::Gannet, .90f};
        case Model::Jesko:       return {Model::Gannet, 1.035f};
        case Model::Huayra:      return {Model::Monarch, .96f};
        case Model::LaFerrari:   return {Model::Vesper, 1.04f};
        case Model::Nevera:      return {Model::Relay, .93f};
        case Model::Valkyrie:    return {Model::Vesper, .97f};
        case Model::AMGOne:      return {Model::Caldera, .98f};
        case Model::McLarenF1:   return {Model::Monarch, 1.08f};
        case Model::Revuelto:    return {Model::SVJ, 1.025f};
        case Model::FordGT:      return {Model::Caldera, .93f};
        case Model::GT3RS:       return {Model::MissionS, 1.03f};
        case Model::F40:         return {Model::Gannet, .99f};
        case Model::GTR:         return {Model::Caldera, .87f};
        case Model::LFA:         return {Model::Peregrine, 1.08f};

        case Model::H2R:         return {Model::Kite, 1.015f};
        case Model::Panigale:    return {Model::Kite, .96f};
        case Model::M1000RR:     return {Model::Kite, 1.045f};
        case Model::R1M:         return {Model::Kite, .92f};
        case Model::Fireblade:   return {Model::Kite, 1.06f};
        case Model::RSV4:        return {Model::Kite, .94f};
        case Model::GSXR:        return {Model::Kite, .985f};
        case Model::Hayabusa:    return {Model::Kite, .88f};
        case Model::ZX14:        return {Model::Kite, .85f};
        case Model::SuperDuke:   return {Model::Brontide, 1.04f};
        case Model::Streetfighter: return {Model::Kite, .90f};
        // Three firing events per cycle in place of four.
        case Model::SpeedTriple: return {Model::SpeedTriple, .75f};
        case Model::Brutale:     return {Model::Kite, 1.025f};
        case Model::Ego:         return {Model::Marlin, 1.11f};
        case Model::Lightning:   return {Model::Aster, .96f};
        case Model::H2SX:        return {Model::Kite, .95f};
        case Model::Diavel:      return {Model::Kite, .82f};
        case Model::Rocket:      return {Model::SpeedTriple, .68f};
        case Model::S1000XR:     return {Model::Kite, .975f};
        case Model::SuperAdventure: return {Model::Brontide, .93f};
        default: return {id, 1.f};
        }
    }

    void everydayDrive(const Vehicle& v, const Spec& s, float load, float motor, float dt, bool changed) {
        const auto& engine = engines[int(v.model) - int(Model::Civic)];
        if (changed) {
            lowEngine.source(Track::samples(engine.low), 0);
            highEngine.source(Track::samples(engine.high), 0);
        }
        const bool hybrid = v.model == Model::Vale;
        const float speed = std::abs(v.speed());
        const float revs = sat((v.rpm - s.idle) / (s.redline - s.idle));
        // The hybrid rolls away on its motor. Let combustion join under load and fade on overrun.
        const float firing = v.rpm <= 0.f || s.electric ? 0.f : hybrid ?
            std::max(smooth(.18f,.46f,load), smooth(8.f,18.f,speed)*smooth(.02f,.16f,load)) : 1.f;
        ignition = changed ? firing : damp(ignition,firing,firing > ignition ? 10.f : 5.f,dt);
        const float passing = smooth(.36f,.94f,load);
        const float voice = ignition * (hybrid ? .74f : v.model == Model::Headland ? 1.08f : 1.f) *
                            (.095f + .12f*revs + .11f*load + .15f*passing);
        const float cutoff = lerp(1350.f,5200.f,passing) * (1.f - .45f*cabin);
        const float turning = s.electric ? smooth(0.f,.065f,revs) : smooth(0.f,2.5f,speed);
        const float recovery = turning * v.regeneration;
        const float pull = turning * (.16f + .84f*load) * (1.f - v.regeneration);
        const float level = s.electric ? .19f*pull : voice;
        // Both takes follow the same crank or shaft through the mixer's usable pitch overlap.
        const float upper = smooth(.52f*engine.highRpm, 1.92f*engine.lowRpm, v.rpm);
        lowEngine.loop(level*std::sqrt(1.f-upper),clamp(v.rpm/engine.lowRpm,.52f,1.94f),motor,dt,cutoff);
        highEngine.loop(level*std::sqrt(upper),clamp(v.rpm/engine.highRpm,.52f,1.94f),motor,dt,cutoff);
        intake.loop(voice*(.08f + .32f*passing),.63f + 1.04f*revs,motor,dt,cutoff);

        // The hybrid's motor follows road speed even when the petrol engine is stopped.
        const float shaft = hybrid ? sat(speed/s.maxSpeed) : revs;
        pulse.loop(hybrid ? .105f*pull : 0.f,.57f + .94f*shaft,motor,dt,2100.f);
        reduction.loop((hybrid ? .067f : s.electric ? .093f : 0.f)*pull,.55f + 1.15f*shaft,motor,dt,2800.f);
        regeneration.loop((hybrid ? .086f : s.electric ? .15f : 0.f)*recovery,
                          (hybrid ? .54f : .68f) + .97f*shaft,motor,dt,2600.f);
        if (!paused && !changed && shifting && !v.shifting() && v.shiftTime > 0.f)
            shift.hit(.45f,(.035f + .06f*passing)*motor,.88f,1650.f);
        shifting = !paused && !s.cvt() && !s.electric && v.shifting();
    }

    void drivetrain(const Vehicle& v, const Spec& s, float gas, float dt, float duck, bool changed) {
        // The driver's foot stays down at the limiter. Track sustained
        // engine load, leaving the combustion texture intact through a cut.
        const float load=sat(gas)*(v.shifting() && !s.cvt() ? .45f : 1.f);
        const float drive=v.damage.exploded() ? 0.f : master;
        const float motor=drive*duck*(1.f-.14f*cabin);
        if (everyday(v.model)) {
            everydayDrive(v,s,load,motor,dt,changed);
            return;
        }
        const float rpm=sat((v.rpm-s.idle)/(s.redline-s.idle));
        const float muffler=lerp(18000.f,3600.f,cabin);
        const auto [mix, tune]=voicing(v.model);
        const bool svj=mix==Model::SVJ, monarch=mix==Model::Monarch;
        const bool twelve=svj || monarch || mix==Model::Vesper;
        const bool p1=mix==Model::P1, gannet=mix==Model::Gannet;
        const bool blower=mix==Model::Tern, kestrel=mix==Model::Kestrel;
        const bool stingray=mix==Model::Stingray, tour=mix==Model::GoldWing;
        const bool v8=blower || kestrel || p1 || gannet || stingray;
        const bool caldera=mix==Model::Caldera, peregrine=mix==Model::Peregrine;
        const bool boxer=mix==Model::MissionS;
        const bool triple=mix==Model::SpeedTriple, brontide=mix==Model::Brontide;
        const bool kite=mix==Model::Kite || triple;
        const bool w16=v.model==Model::Chiron, huayra=v.model==Model::Huayra;
        const bool turbo=p1 || gannet || caldera || huayra;
        const bool hybrid=p1 || mix==Model::Vesper || v.model==Model::Caldera ||
                          v.model==Model::AMGOne || v.model==Model::Revuelto;
        const bool supercharged=v.model==Model::H2R || v.model==Model::H2SX;
        const bool wraith=mix==Model::Wraith, aster=mix==Model::Aster;
        const bool marlin=mix==Model::Marlin, alba=mix==Model::Alba;
        const bool longtail=mix==Model::Meridian, relay=mix==Model::Relay;
        const float tone=tune*(aster ? 1.22f : wraith ? 1.10f : marlin ? .94f : longtail ? .72f :
                         alba ? .82f : relay ? 1.06f : mix==Model::Parallax ? .91f : 1.f);
        // The burst starts low. Let the rotor gather speed behind it and coast down
        // on release, independently of shifts in the vehicle's own transmission.
        if (changed) flow=surge=0;
        flow=damp(flow,paused ? 0.f : v.burn,v.burn>flow ? 23.f : 10.f,dt);
        surge=damp(surge,flow,flow>surge ? 4.6f : 5.8f,dt);
        const float boostGain=drive*(1.f-.36f*cabin);
        const float spin=.72f+.36f*surge+.12f*smooth(4.f,94.f,v.speed());
        const float rate=s.electric ? tone*(s.bike ? 1.12f : .93f)
            : std::sqrt(tune)*(s.bike ? 1.18f : twelve || w16 || blower ? .84f : turbo ? 1.03f : .94f);
        const float fan=supercharged ? .36f : s.bike || turbo ? .29f : .19f;
        const float depth=s.electric ? .26f : s.bike ? .36f : turbo ? .40f : .46f;
        nitro.loop(depth*flow*(1.33f-.33f*surge),rate*(.85f+.17f*flow+.10f*surge),boostGain,dt,muffler);
        compressor.loop(s.electric ? 0.f : fan*surge,rate*spin,boostGain,dt,muffler);
        inverter.loop(s.electric ? .31f*surge : 0.f,rate*spin,boostGain,dt,muffler);
        const bool grouped=v.model==Model::Panigale || v.model==Model::Streetfighter ||
                           v.model==Model::Diavel || v.model==Model::RSV4 || v.model==Model::R1M;
        const float running=!s.electric && v.rpm>0.f ? 1.f : 0.f;
        const float rise=smooth(.015f,.26f,rpm+.092f*load);
        const float full=smooth(.31f,.71f,rpm);
        const float voice=running*(.17f+.115f*rpm+.31f*load)*std::sqrt(rise);
        const float revs=v.rpm*tune;
        const auto ratio=[revs](float anchor) {return clamp(revs/anchor,.52f,1.94f);};
        // Leave pitch travel up to the limiter on the sustained layers.
        const float minAnchor=mix==v.model ? 0.f : s.redline*tune/1.94f;
        const auto sustain=[&](float anchor) {return ratio(std::max(anchor,minAnchor));};

        // Keep the lower exhaust orders through a shift. Unloading the
        // intake and higher harmonics makes a lift distinct from coasting.
        const float pitch=tune*(stingray ? .79f : tour ? .73f : kite ? 1.22f : svj ? .96f : peregrine ? 1.07f :
                          p1 ? .98f : gannet ? .91f : blower ? .77f :
                          brontide ? .76f : monarch ? .82f : boxer ? .84f : .89f);
        const float bottom=running*(.19f+.22f*load+.056f*full);
        const float bassMix=stingray ? .81f : tour ? .31f : svj ? .56f :
                            blower ? .87f : monarch ? .78f : kestrel ? .64f :
                            v8 ? .49f : brontide ? .41f : twelve || peregrine ? .37f : .0f;
        const float idleWeight=tour ? .145f : brontide ? .12f : kite ? .19f : .265f;
        idle.loop(running*idleWeight*std::sqrt(1.f-rise),pitch*(.97f+.29f*rise),motor,dt,muffler);
        // Slow the lowest orders above the knee so the weight stays in the
        // bass near redline instead of rising out of it.
        const auto climb=[rpm](float slope,float knee) {
            return slope*std::min(rpm,knee)+.28f*std::max(0.f,rpm-knee);
        };
        rumble.loop(bottom*(1.f-.79f*bassMix)*(caldera ? .25f : s.bike ? .38f : .89f),
                    pitch*(.74f+climb(.85f,boxer ? 1.f : kite ? 0.f : .55f)),motor,dt,1750.f);
        const float chest=stingray ? .46f : blower || svj || caldera ? .40f : kestrel ? .36f :
                          gannet || monarch || brontide ? .34f : p1 ? .30f : twelve ? .28f :
                          peregrine ? .26f : tour ? .20f : kite ? .16f : 0.f;
        growl.loop(bottom*chest*(.35f+.65f*load),pitch*(.80f+.40f*rpm),motor,dt,1900.f);
        torqueBed.loop(bottom*bassMix,pitch*(.78f+.76f*rpm),motor,dt,2350.f);
        // Leave room for electric assist in the Revuelto's SVJ mix.
        const float inductionLoad=v.model==Model::Revuelto ? .12f : .235f;
        intake.loop(running*(s.bike ? .67f : 1.f)*(.036f+inductionLoad*load+.053f*rise),
                    std::min(pitch,1.22f)*(.63f+(kite ? .97f : 1.08f)*rpm),motor,dt,muffler);

        // Each anchor is the recorded engine speed, so one factor keeps the
        // layers of an engine in tune. It also holds redline under the pitch
        // ceiling. A layer that would reach the ceiling fades out first.
        const float crank=stingray ? 1.12f : blower ? 1.15f : gannet ? 1.075f : p1 ? 1.03f : 1.085f;
        eight.loop(v8 ? voice*(turbo ? .82f-.41f*full : .70f) : 0.f,sustain(4260.f*crank),motor,dt,muffler);
        headers.loop(v8 ? voice*(turbo ? .40f*(1.f-full) : .52f) : 0.f,ratio(4092.f*crank),motor,dt,muffler);
        // The W16 keeps an eight-cylinder bank below a 16/12-speed upper order.
        // Trade part of the boosted top end for that order, or vice versa on the Huayra.
        const float spool=turbo ? voice*std::sqrt(full) : 0.f;
        boost.loop(spool*(p1 ? .79f : caldera ? .69f : huayra ? .21f : w16 ? .20f : .55f),
                   sustain(caldera ? 5650.f : 5964.f*crank),motor,dt,muffler);
        flatSix.loop(tour ? voice*.57f : boxer ? voice*.89f : 0.f,
                     sustain(tour ? 5020.f : 4660.f),motor,dt,tour ? std::min(3900.f,muffler) : muffler);
        six.loop(tour ? voice*.31f : caldera ? voice*(.82f-.16f*full) : boxer ? voice*.29f : 0.f,
                 sustain(tour ? 5300.f : caldera ? 4920.f : 4350.f),motor,dt,muffler);
        const float bank=svj ? .89f : monarch ? 1.05f : .90f;
        lug.loop(twelve ? voice*(monarch ? .81f : .64f)*(1.f-full) : 0.f,ratio(3978.f*bank),motor,dt,muffler);
        const float upper=voice*((monarch ? .32f : .45f)+.45f*full);
        v12.loop(w16 ? .35f*spool : twelve ? upper-(huayra ? .21f*spool : 0.f) : 0.f,
                 sustain(5826.f*(w16 ? .75f : bank)),motor,dt,muffler);
        ten.loop(peregrine ? voice*(.57f+.32f*full) : 0.f,ratio(5810.f),motor,dt,muffler);
        // The V4s and crossplane R1 retain paired pulses beneath the rising four.
        const float pairs=grouped ? bottom*(.42f-.17f*full) : 0.f;
        twin.loop(brontide ? running*(.23f+.23f*rise+.19f*load) : pairs,
                  tune*(.65f+1.15f*rpm),motor,dt,muffler);
        // A low-revving triple would never lift the race loop above its pitch floor.
        // Keep that energy in the lower exhaust take instead.
        const float top=kite ? voice*(.87f-.10f*smooth(.72f,1.f,rpm))*std::sqrt(full) : 0.f;
        const float lower=triple ? top : kite ? top*(1.f-smooth(6000.f,14500.f,s.redline*tune)) : 0.f;
        four.loop(kite ? bottom*.84f-pairs+.35f*lower : 0.f,tune*(.68f+.95f*rpm),motor,dt,3200.f);
        const float mid=voice*((supercharged ? .62f : .79f)-.50f*full);
        moto.loop(kite ? mid+.55f*lower : brontide ? voice*.33f*full : 0.f,
                  sustain(triple ? 5400.f : kite ? 8100.f : 8700.f),motor,dt,muffler);
        race.loop(top-lower,ratio(11850.f),motor,dt,muffler);

        const float turning=smooth(0.f,.066f,rpm);
        const float traction=s.electric ? turning*(1.f-.74f*v.regeneration) : hybrid ? .13f*load : 0.f;
        const float torque=traction*(.44f+.56f*load);
        pulse.loop((aster ? .32f : wraith ? .36f : alba ? .41f : .48f)*torque,
                   tone*(.68f+climb(.89f,alba ? 1.f : .45f)),motor,dt,3100.f);
        reduction.loop((s.bike ? .23f : alba ? .41f : longtail ? .46f : .34f)*torque,
                       tone*(.64f+.93f*rpm),motor,dt,muffler);
        const float stator=!s.electric ? 0.f : alba ? .10f : longtail ? .19f : wraith ? .20f :
                           aster ? .18f : relay ? .25f : .22f;
        field.loop(stator*torque,tone*(.58f+.92f*rpm),motor,dt,muffler);
        flux.loop((wraith || relay ? .115f : .063f)*torque,tone*(.56f+.95f*rpm),motor,dt,muffler);
        belt.loop(supercharged ? voice*.17f : (wraith || marlin || blower) ? turning*(.06f+.095f*load) : 0.f,
                  supercharged ? tune*(.71f+1.08f*rpm) : .53f+.8f*rpm,motor,dt,9300.f);
        straight.loop((longtail || marlin || blower || peregrine) ? torque*.33f +
                      voice*(blower ? .31f : .24f) : 0.f, .76f+.82f*rpm,motor,dt,3600.f);
        induction.loop((s.electric || caldera) ? traction*load*(.24f-.12f*rpm) : 0.f,
                       tone*(.51f+.96f*rpm),motor,dt,muffler);
        regeneration.loop(v.regeneration*turning*(s.electric ? .16f : .06f),
                          tone*(.57f+.97f*rpm),motor,dt,muffler);
        if (!paused && !changed) {
            if (shifting && !v.shifting() && v.shiftTime>0)
                shift.hit(s.bike ? .23f : .8f,(.17f+.14f*load)*motor);
            if (v.exhaustPulse>.46f && v.exhaustPulse > lastPulse+.13f) {
                if (load<.33f && !v.shifting()) overrun.hit(v.exhaustPulse,.31f*motor);
                else blip.hit(v.exhaustPulse,.26f*motor);
                if (turbo || kestrel) bypass.hit(v.exhaustPulse,(turbo ? .23f : .11f)*motor);
            }
        }
        lastPulse=v.exhaustPulse;
        shifting=!paused && v.shifting();
    }

    // An opponent's own engine recording and the engine speed of that take.
    std::pair<TConstArrayView<uint8>, float> engineOf(Model id) const {
        if (everyday(id)) {
            const auto& engine = engines[int(id) - int(Model::Civic)];
            return {Track::samples(engine.high),float(engine.highRpm)};
        }
        switch (id) {
        case Model::Kestrel: case Model::P1: case Model::Gannet: case Model::Tern: case Model::Stingray:
            return {headers.samples(), 5350.f};
        case Model::Vesper: case Model::SVJ: case Model::Monarch: return {v12.samples(), 5826.f};
        case Model::Peregrine: return {ten.samples(), 5810.f};
        case Model::Caldera: return {boost.samples(), 5964.f};
        case Model::MissionS: case Model::GoldWing: return {flatSix.samples(), 5430.f};
        case Model::Kite: return {race.samples(), 11850.f};
        case Model::SpeedTriple: return {four.samples(), 5400.f};
        case Model::Brontide: return {moto.samples(), 8700.f};
        default: return {field.samples(), 0.f};
        }
    }

    struct Passing {
        int id = 0;
        V3 p{}, velocity{};
        float yaw = 0.f, pitch = 0.f, speed = 0.f, rank = 0.f;
        const Vehicle* rival = nullptr;
    };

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
        // Other vehicles retain velocity but no previous pose. Match the lens interpolation time.
        const float lag = clamp(FixedDt - float(game.accumulator), 0.f, FixedDt);
        std::array<Passing, TrafficVoices> nearest{};
        // The faster and closer a body goes by, whichever way, the harder its air hits.
        const V2 forward = dir(v.yaw);
        const Spec& own = spec(v.model);
        float blast = 0.f;
        const auto brush = [&](V3 p, V3 velocity, float length, float width) {
            const V3 gap = p - v.p;
            if (len2(gap) > 20.f * 20.f || std::abs(gap.z) > 3.f) return;
            const float along = dot(gap.xy(), forward), aside = cross(forward, gap.xy());
            const float rate = len((v.velocity - velocity).xy());
            const float force = smooth(10.f, 55.f, rate) * smooth(3.4f, .4f, std::abs(aside) - .5f * (width + own.width)) *
                                smooth(std::max(4.f, .08f * rate), 0.f, std::abs(along) - .5f * (length + own.length));
            if (force <= blast) return;
            blast = force;
            gust.place(listener + V3{right(forward) * std::copysign(4.f, aside) + forward * clamp(along, -4.f, 4.f), 0}, 0, 0);
        };
        const auto consider = [&](Passing car, float range, float priority) {
            car.p -= car.velocity * lag;
            const float d2 = len2(car.p - listener);
            if (d2 >= range * range) return;
            // Favor a voice in use so a close pack does not trade places every frame.
            const bool heard = std::find(assigned.begin(), assigned.end(), car.id) != assigned.end();
            car.rank = d2 * priority * (heard ? .7f : 1.f);
            for (int i = 0; i < limit && car.id; ++i)
                if (!nearest[i].id || car.rank < nearest[i].rank) std::swap(nearest[i], car);
        };
        for (const TrafficCar& car : game.traffic.cars) {
            if (!car.damage.exploded()) consider({car.id, car.p, car.velocity, car.yaw, car.pitch, car.speed}, 80.f, 1.f);
            brush(car.p, car.velocity, 2 * car.halfLength(), 2 * car.halfWidth());
        }
        const Race& event = game.race;
        for (int i = 0; i < int(event.opponents()); ++i) {
            if (!event.rivals[i].here || event.rivals[i].out()!=Mode::Road) continue;
            const Vehicle& car = event.rivals[i].car;
            if (!car.damage.exploded()) consider({-1 - i, car.p, car.velocity, car.yaw, car.pitch, 0.f, 0.f, &car}, 140.f, .25f);
            brush(car.p, car.velocity, spec(car.model).length, spec(car.model).width);
        }
        gust.loop(cut ? 0.f : .62f * blast * outside, .85f + .3f * blast, master, dt, cutoff);

        // Only IDs survive the frame. Count fading voices against the cap.
        int occupied = TrafficVoices - std::count(assigned.begin(), assigned.end(), 0);
        for (int i = 0; i < TrafficVoices; ++i) {
            if (!assigned[i]) continue;
            const bool keep = std::any_of(nearest.begin(), nearest.end(), [&](const Passing& car) {
                return car.id == assigned[i];
            });
            if (keep && !cut) continue;
            if (traffic[i].release(cut || occupied > limit ? 0.f : master, dt)) {
                assigned[i] = 0;
                --occupied;
            }
        }
        for (const Passing& car : nearest) {
            if (!car.id) break;
            const auto [mix, tune] = car.rival ? voicing(car.rival->model) : std::pair<Model, float>{};
            const auto [bank, anchor] = car.rival ? engineOf(mix) : std::pair{TConstArrayView<uint8>(trafficPCM), 0.f};
            auto slot = std::find(assigned.begin(), assigned.end(), car.id);
            if (slot == assigned.end()) {
                if (occupied >= limit) continue;
                slot = std::find(assigned.begin(), assigned.end(), 0);
                *slot = car.id;
                ++occupied;
                const int index = int(slot - assigned.begin());
                gears[index] = 0;
            }
            const int index = int(slot - assigned.begin());
            // A friend can change cars without leaving the same seat.
            traffic[index].source(bank, index * (bank.Num() / TrafficVoices / int32(sizeof(int16)) * int32(sizeof(int16))));
            // The lens hangs behind the car. Hear whoever is alongside from the driver's seat, fully to one side.
            const V3 seat = car.p - v.p;
            const float beside = smooth(14.f, 4.f, len(seat));
            const V3 from = lerp(car.p - listener, seat, beside);
            const float distance = len(from);
            // Use physical velocities so a camera cut never produces a fly-by.
            const float closing = dot(v.velocity - car.velocity, unit(car.p - listener));
            const float doppler = clamp(343.f / (343.f - closing), .85f, 1.2f);
            float rate = lerp(.8f, 1.2f, sat(car.speed / 30.f));
            float gain = .18f * (5.f / std::max(5.f, distance)) * sat((80.f - distance) / 20.f);
            float air = cutoff;
            if (car.rival) {
                const Spec& s = spec(car.rival->model);
                // A friend's engine speed is the real one.
                const bool real = event.tag() || event.rivals[-1 - car.id].person();
                float rpm = real ? car.rival->rpm : courseRevs(*car.rival, gears[index]);
                // On the grid everyone plays with the pedal, more and more toward GO.
                if (!real && event.elapsed < 0.f && !s.electric)
                    rpm += lerp(.18f, .52f, sat(1.f + event.elapsed / 3.f)) * s.redline *
                           std::pow(std::max(0.f, std::sin((3.1f + .41f * index) * event.elapsed + 1.7f * index)), 2.f);
                const float revs = rpm / s.redline;
                const float effort = .2f * car.rival->accelDemand + .3f * revs;
                // Leave room for Doppler below the engine's pitch ceiling of two.
                const float reference = mix == s.model ? anchor : std::max(anchor, s.redline * tune / 1.66f);
                rate = s.electric && !everyday(mix) ? tune * (.55f + 1.05f * revs) : clamp(rpm * tune / reference, .52f, 1.66f);
                gain = (s.electric ? 1.4f * effort * smooth(0.f, .05f, revs) : rpm > 0.f ? .5f + effort : 0.f) *
                       .42f * (6.f / std::max(6.f, distance)) * sat((140.f - distance) / 40.f) *
                       (1.f + .35f * beside) * (1.f + .5f * car.rival->burn);
                if (everyday(mix)) {
                    gain *= s.electric ? .38f : .58f;
                    if (mix == Model::Vale) gain *= smooth(.05f,.42f,car.rival->accelDemand);
                }
                air = std::min(cutoff, lerp(18000.f, 5000.f, sat(distance / 140.f)));
            }
            Track& voice = traffic[index];
            voice.place(listener + from, car.yaw, car.pitch);
            voice.loop(gain * outside, rate * doppler, master, dt, air);
        }
    }

    void updateDoors(const Game& game, float dt, float outside, float cutoff) {
        float level = 0.f;
        for (std::size_t i = 0; i < doors.size(); ++i) {
            const float before = std::exchange(doors[i], game.doors[i]);
            if (before == doors[i]) continue;
            const V3 at = Garages[i].shutter().base + Up * 3.f;
            const float near = smooth(45.f, 4.f, len(at - game.camera().p));
            if (near <= level) continue;
            level = near;
            shutter.place(at, 0, 0);
            // It meets the floor.
            if (doors[i] == 0.f && !paused) chassis.hit(.35f, .3f * near * master * outside);
        }
        shutter.loop(.5f * level * outside, 1.f, master, dt, cutoff);
    }

    static float rotorDemand(const Airfield::Pilot& pilot) {
        const auto& p = pilot.plane;
        const auto& type = skyport::airframe(p.craft);
        const float bank = sat(std::hypot(p.pitch, p.roll));
        const float climb = clamp(p.velocity.z / skyport::climbSpeed(p.craft), -1.f, 1.f);
        // A drone coasts through the inverted half of a flip before catching itself.
        const float lift = pilot.grounded ? 0.f : (.38f + .21f * climb + .16f * bank) * sat(2.f * p.frame().z.z);
        return sat(std::max(lift, p.power) + .13f * sat(p.speed / type.top) + .15f * smooth(1.f, 3.f, pilot.load));
    }

    // Close and distant rotors share the same recordings and flight response.
    void rotors(const Airfield::Pilot& pilot, Track& rotor, Track& drive, float shaft, float doppler,
                float gain, float cutoff, float dt) {
        const auto& p = pilot.plane;
        const auto& type = skyport::airframe(p.craft);
        const float size = std::max(type.halfSpan, .5f * (type.nose + type.tail));
        const float pace = sat(p.speed / type.top);
        // The previous pose is also available on a friend's aircraft, where the
        // pilot's control rates aren't sent over the network.
        const float roll = clamp(wrapAngle(p.roll - pilot.last.roll) / (FixedDt * radians(type.rollRate)), -1.f, 1.f);
        const float pitch = clamp(wrapAngle(p.pitch - pilot.last.pitch) / (FixedDt * radians(type.pitchRate)), -1.f, 1.f);
        const float turn = clamp(wrapAngle(p.yaw - pilot.last.yaw) / (2.f * FixedDt), -1.f, 1.f);
        const float swing = sat(std::hypot(roll, pitch));
        const V3 stick = pilot.grounded ? V3{} : pilot.stick;
        const float cyclic = sat(len(stick.xy()));
        const float work = sat(shaft + .16f * swing + .12f * std::abs(turn) + .11f * cyclic);
        if (skyport::drone(p.craft)) {
            // Stick leads the change in attitude. On a reversal the two pairs
            // cross in pitch as the motors on the other side take the load.
            const float tune = lerp(1.22f, .71f, sat((size - .7f) / 1.75f));
            const float rate = tune * (.64f + .70f * shaft + .055f * pace + .052f * cyclic + .04f * swing) * doppler;
            const float command = .061f * stick.x + .052f * stick.y + .052f * stick.z;
            const float split = .01f + clamp(command + .085f * roll + .074f * pitch + .07f * turn, -.16f, .16f);
            const float buzz = gain * (.058f + .18f * work);
            const float filter = std::min(cutoff, 1350.f + 6300.f * work * work);
            rotor.loop(buzz * (1.f + split), clamp(rate * (1.f + split), .5f, 1.98f), master, dt, filter);
            drive.loop(.91f * buzz * (1.f - split), clamp(rate * (1.f - split), .5f, 1.98f), master, dt, filter);
        } else {
            // The governor holds blade speed. Collective, forward flight and
            // descending through the wake change the bite more than the pitch.
            const float mass = sat((size - 3.4f) / 12.f);
            const float descent = smooth(.04f, .56f, -p.velocity.z / skyport::climbSpeed(p.craft));
            const float wake = descent * (1.f - .54f * pace) + .42f * smooth(1.1f, 2.6f, pilot.load);
            const float bite = sat(.42f * work + .23f * pace + .57f * wake + .25f * swing + .16f * cyclic);
            const float rate = propSpeed(p.craft, .73f + .27f * smooth(0.f, .78f, shaft)) / (4.f * Tau);
            rotor.loop(gain * (.21f + .26f * bite + .042f * mass), rate * doppler, master, dt,
                       std::min(cutoff, 890.f + 6900.f * bite * bite));
            const float turbineRate = .81f + .35f * shaft + .055f * std::abs(turn) + .036f * cyclic - .19f * mass;
            drive.loop(gain * (.094f + .14f * work), turbineRate * doppler, master, dt, cutoff);
        }
    }

    void friendRotors(const Game& game, V3 listener, V3 velocity, float dt, float outside, float cutoff) {
        int next = -1;
        float gain = 0.f;
        for (int i = 0; i < int(game.race.rivals.size()); ++i) {
            const auto& rival = game.race.rivals[i];
            const auto& p = rival.pilot.plane;
            if (rival.out() != Mode::Plane || !skyport::rotorcraft(p.craft) || p.damage >= 1.f || rival.pilot.impact > 0.f) continue;
            const float reach = skyport::drone(p.craft) ? 24.f : 95.f;
            const float distance = len(p.p - listener);
            const float level = (.33f + .67f * sat(p.power)) * (reach / std::max(reach, distance)) * smooth(10 * reach, 6 * reach, distance);
            if (level > gain * (next == rotorSeat ? 1.4f : i == rotorSeat ? .71f : 1.f)) {
                next = i;
                gain = level;
            }
        }
        if (next < 0 && rotorSeat < 0) return;
        const bool drone = next >= 0 && skyport::drone(game.race.rivals[next].pilot.plane.craft);
        const auto sample = drone ? motors.samples() : blades.samples();
        if (next != rotorSeat || distantRotor.samples().GetData() != sample.GetData()) {
            const bool quiet = distantRotor.release(master, dt), still = distantDrive.release(master, dt);
            if (!quiet || !still) return;
            rotorSeat = next;
            if (next < 0) return;
            distantRotor.source(sample, BytesPerSecond / 3);
            distantDrive.source(drone ? motors.samples() : turbine.samples(), BytesPerSecond);
        }
        const auto& pilot = game.race.rivals[next].pilot;
        const auto& p = pilot.plane;
        const float closing = dot(velocity - p.velocity, unit(p.p - listener));
        const float doppler = clamp(343.f / std::max(1.f, 343.f - closing), .75f, 1.35f);
        const float air = std::min(cutoff, lerp(7200.f, 650.f, smooth(10.f, drone ? 200.f : 850.f, len(p.p - listener))));
        for (Track* track : {&distantRotor, &distantDrive}) track->place(p.p, p.yaw, p.pitch);
        rotors(pilot, distantRotor, distantDrive, rotorDemand(pilot), doppler, .82f * gain * outside, air, dt);
    }

    void updateAircraft(const Game& game, float dt, float outside, float cutoff) {
        const V3 listener = game.camera().p;
        const V3 velocity = flying ? game.pilot.plane.velocity : game.player.velocity;
        gunfire(game, listener);
        friendRotors(game, listener, velocity, dt, outside, cutoff);
        const auto level = [&](const Airfield::Flight& flight) {
            if (skyport::rotorcraft(flight.craft) || flight.damage >= 1.f) return 0.f;
            const float distance = len(flight.p - listener);
            constexpr float loudness[]{1.f, 1.5f, .45f, 1.15f};
            return (skyport::flyable(flight.craft) ? 1.2f : loudness[int(flight.craft)]) * (.06f + flight.power * flight.power) *
                   (170.f / std::max(170.f, distance)) * (1.f - smooth(1500.f, 2800.f, distance)) *
                   smooth(0.f, .02f, flight.power);
        };
        std::vector<Airfield::Flight> flights = game.airfield.flights;
        for (const auto& rival : game.race.rivals) flights.push_back(rival.out() == Mode::Plane ? rival.pilot.plane : Airfield::Flight{}); // Silent without power.
        int next = 0;
        for (int i = 1; i < int(flights.size()); ++i)
            if (level(flights[i]) > level(flights[next]) * (next == loudest ? 1.5f : i == loudest ? .67f : 1.f)) next = i;
        if (next != loudest && loudest >= 0) {
            // Let the last one die away before the voices move.
            const bool quiet = roar.release(master, dt), still = thunder.release(master, dt);
            if (!quiet || !still) return;
        }
        loudest = next;
        const auto& flight = flights[next];
        const float distance = len(flight.p - listener), gain = level(flight);
        const float closing = dot(velocity - flight.velocity, unit(flight.p - listener));
        const float doppler = clamp(343.f / std::max(1.f, 343.f - closing), .75f, 1.35f);
        // Air swallows the hiss first, which leaves a distant take off as a low growl.
        const float air = std::min(cutoff, lerp(7000.f, 420.f, std::sqrt(sat(distance / 1800.f))));
        for (Track* track : {&roar, &thunder}) track->place(flight.p, flight.yaw, flight.pitch);
        roar.loop(.36f * gain * outside, .52f * doppler * lerp(.8f, 1.f, flight.power), master, dt, air);
        thunder.loop(.42f * gain * outside, .60f * doppler, master, dt, std::min(air, 1200.f));
    }

    // How much of each recording a boat's engines take, and how it is tuned. In the order of Vessel.
    struct Motor { float eight, moto, four, lug, rumble, turbine, fan, hum, tune; };
    static constexpr std::array<Motor, BoatCount> Motors{{
        {0, .50f, .22f, 0, .06f, 0, 0, 0, 1.f},           // RXP-X
        {0, 0, 0, 0, 0, 0, 0, .16f, 1.25f},               // Midge
        {0, .30f, .60f, 0, .06f, 0, 0, 0, .95f},          // Zodiac
        {.50f, 0, 0, 0, .12f, 0, 0, 0, 1.f},              // MasterCraft
        {.38f, 0, .16f, 0, .08f, 0, 0, 0, 1.1f},          // Whaler
        {.66f, 0, 0, 0, .22f, 0, 0, 0, 1.05f},            // Cigarette
        {0, 0, 0, 0, .18f, .30f, .16f, 0, 1.f},           // Mystic
        {0, 0, 0, 0, .16f, .36f, .20f, 0, 1.15f},         // Hydroplane
        {0, 0, 0, 0, 0, 0, .05f, .18f, 1.f},              // Selkie
        {.42f, 0, 0, 0, .16f, 0, 0, 0, .85f},             // Riva
        {0, 0, 0, .16f, .18f, .22f, .08f, 0, .7f},        // Wally
        {0, 0, 0, .44f, .50f, 0, 0, 0, .6f},              // Sable Star
        {0, 0, 0, 0, 0, 0, 0, 0, 1.f},                    // AC75
        {0, 0, 0, 0, 0, 0, 0, 0, 1.f},                    // Spindrift
        {.55f, 0, 0, 0, .10f, 0, .22f, 0, 1.f},           // Airboat
        {0, 0, 0, .80f, .52f, 0, 0, 0, .55f},             // Damen
        {0, 0, 0, .68f, .34f, 0, 0, 0, .65f},             // Rimehook
        {0, 0, 0, .60f, .48f, 0, 0, 0, .6f},              // Cormorant
        {0, 0, 0, .46f, .22f, .10f, 0, 0, .95f},          // Response
        {.42f, 0, .14f, 0, .08f, 0, 0, 0, 1.15f},         // Constable
        {.45f, 0, 0, .15f, .24f, 0, 0, 0, .8f},           // Elco
        {0, 0, 0, .22f, .08f, 0, .30f, 0, 1.f},           // Griffon
        {0, 0, 0, 0, .16f, .20f, 0, .10f, .75f},          // Nocturne
        {0, 0, 0, 0, 0, .22f, .12f, .14f, 1.1f},          // Ember
        {0, 0, 0, 0, 0, 0, 0, .12f, .6f},                 // Gondola
        {0, 0, 0, 0, 0, 0, .08f, .24f, .9f},              // Ion
    }};

    // Engines, water along the hull and slams.
    void updateBoat(const Game& game, float dt, float outside, float cutoff, bool changed) {
        const Boat& boat = game.skipper.boat;
        const Hull& h = hullOf(boat.vessel);
        const Motor& m = Motors[std::size_t(boat.vessel)];
        const float speed = len(boat.velocity.xy()), fast = sat(speed / h.top), load = sat(std::abs(boat.power));
        const bool aloft = h.drive == Drive::Air || h.drive == Drive::Ion;
        if (changed) shaftSpeed = soaking = lastSlam = lastKnock = 0.f;
        if (!paused) {
            // Out of the water nothing holds the screw back, so it screams until the hull is down again.
            const bool racing = !aloft && boat.air > .04f;
            shaftSpeed = damp(shaftSpeed, .10f + .48f * load + .30f * fast + .12f * boat.boost + (racing ? .55f * load : 0.f),
                              racing ? 18.f : 5.5f, dt);
            if (boat.slam > lastSlam + .5f && boat.slam > 1.6f) {
                const float force = smooth(1.f, 12.f, boat.slam);
                touchdown.hit(.2f + .8f * force, (.16f + .34f * force) * master, clamp(1.35f - .012f * (h.bow + h.stern), .7f, 1.3f));
                soaking = std::max(soaking, .3f + .7f * force);
            }
            if (boat.impact > lastKnock + .5f && boat.impact > .8f) {
                const float force = smooth(.5f, 14.f, boat.impact);
                chassis.hit(.2f + .8f * force, .5f * master);
                if (boat.impact > 5.f) crunch.hit(force, .5f * master);
            }
            lastSlam = boat.slam;
            lastKnock = boat.impact;
            soaking = std::max(0.f, soaking - 1.5f * dt);
        }
        const float engine = master * (.42f + .58f * load) * (1.f - .2f * cabin), rate = m.tune * (.52f + .98f * shaftSpeed);
        const float filter = lerp(18000.f, 5200.f, cabin);
        eight.loop(m.eight, rate, engine, dt, filter);
        moto.loop(m.moto, rate, engine, dt, filter);
        four.loop(m.four, rate, engine, dt, filter);
        lug.loop(m.lug, rate, engine, dt, filter);
        rumble.loop(m.rumble, .8f * rate, engine, dt, 2600.f);
        belt.loop(boat.vessel == Vessel::Cigarette ? .14f * load : 0.f, .7f + shaftSpeed, engine, dt, filter);
        turbine.loop(m.turbine, rate, engine, dt, filter);
        fanOne.loop(m.fan, rate, engine, dt, filter);
        inverter.loop(m.hum, rate, engine, dt, filter);
        // As on the road: the burst starts low, and the rotor gathers speed behind it.
        if (changed) flow = surge = 0.f;
        flow = damp(flow, paused ? 0.f : boat.boost, boat.boost > flow ? 23.f : 10.f, dt);
        surge = damp(surge, flow, flow > surge ? 4.6f : 5.8f, dt);
        const float bore = clamp(1.25f - .15f * std::sqrt(h.halfBeam * 2.f), .8f, 1.08f), burst = master * (1.f - .36f * cabin);
        nitro.loop(.46f * flow * (1.33f - .33f * surge), bore * (.85f + .17f * flow + .10f * surge), burst, dt, filter);
        compressor.loop(.22f * surge, bore * (.72f + .36f * surge + .12f * fast), burst, dt, filter);

        // The hull hisses while it runs and falls silent on its foils or in the air.
        const float touch = sat(1.6f * boat.wet), rush = smooth(1.5f, 24.f, speed) * touch;
        const float slide = std::abs(cross(dir(boat.yaw), boat.velocity.xy())) / std::max(6.f, speed);
        slipstream.loop((.17f * rush + .12f * smooth(.1f, .6f, slide) * rush) * outside, .62f + .35f * fast, master, dt,
                        std::min(cutoff, 700.f + 2600.f * fast));
        rain.loop((.14f * std::sqrt(game.weather.rain) + .10f * rush * (.4f + fast + slide)) * outside, .82f + .3f * fast, master, dt, cutoff);
        jet.loop(.26f * soaking * outside, .74f, master, dt, cutoff);
        const float sails = h.drive == Drive::Sail ? .10f : 0.f;
        wind.loop((.34f * smooth(5.f, 60.f, speed) + sails) * outside, .82f + .3f * fast, master, dt, cutoff);
        scrape.loop(boat.aground ? .34f * smooth(.4f, 12.f, speed) : 0.f, .6f + .4f * fast, master, dt, cutoff);
        shore = damp(shore, 1.f, 5.f, dt);
        harbor.loop(.15f * (1.f - .6f * fast) * outside, 1.f, master, dt, cutoff);
    }

    // Pitch of the signature at full power, and for a propeller its turns a second at pitch 1.
    struct Tone { float full = 1.f, revs = 0.f; int cylinders = 0; };
    static Tone toneOf(skyport::Craft craft) {
        using skyport::Craft;
        switch (craft) {
        case Craft::Mustang:  return {1.74f, 13.75f, 12}; // 3000 rpm: 300 firings and 96 blades a second.
        case Craft::Corsair:  return {1.73f, 13.f, 18};   // 2700 rpm: 405 and 90.
        case Craft::Shrike:   return {1.82f, 15.25f, 12};  // Two screws against each other, 167 crossings a second.
        case Craft::Beaver:   return {1.74f, 22.f, 9};    // 2300 rpm without a gear: 172 and 115.
        case Craft::Extra:    return {1.73f, 26.f, 6};    // 2700 rpm without a gear: 135 and 135.
        case Craft::Hercules: return {1.f, 17.f};         // Held at 1020 rpm: 68 blades a second from four screws.
        case Craft::Petrel:   return {1.f, 30.f};
        case Craft::Jumbo:    return {1.45f};             // 58 turns of the fan a second.
        case Craft::B2:       return {1.2f};
        case Craft::A10:      return {1.9f};
        case Craft::Solace:   return {1.52f};
        case Craft::F16:      return {1.12f};             // Burners have no turns to match, only a size.
        case Craft::SR71:     return {.86f};
        case Craft::Concorde: return {1.05f};
        case Craft::Umbra:    return {1.5f};
        case Craft::Harrow:   return {1.65f};
        case Craft::Scythe:   return {1.18f};
        case Craft::Nacre:    return {.86f};
        case Craft::Sundog:   return {1.32f};
        case Craft::Jester:   return {1.62f};
        case Craft::Wisp:     return {1.8f};
        case Craft::Corona:   return {1.02f};
        case Craft::Cumulus:  return {.70f};
        default: return {};
        }
    }

    void voicePlane(skyport::Craft craft, const Tone& motor) {
        using skyport::Engine;
        const Engine kind = skyport::airframe(craft).engine;
        signature.remake(kind == Engine::Jet ? synth::burner() : kind == Engine::Ion ? synth::ionDrive() :
                         kind == Engine::Piston ? synth::exhaust(motor.cylinders) : synth::buzzsaw());
        if (motor.revs > 0.f) {
            const auto& props = fittings(craft).props;
            const bool contra = props[0].hub.y == 0.f && props[1].radius > 0.f;
            const int count = contra ? 2 : (props[0].hub.y != 0.f ? 2 : 1) * (props[1].radius > 0.f ? 2 : 1);
            airscrew.remake(synth::airscrew(props[0].blades, count, contra, motor.revs));
        }
        voiced = craft;
    }

    Track& report(const Airfield::Flight& plane, const Gun& gun) {
        auto& bank = shots[std::size_t(skyport::family(plane.craft))];
        return bank[gun.serial % bank.size()];
    }

    void gunfire(const Game& game, V3 listener) {
        // Consume both counters even while silent. A missed round can still
        // have the previous hit on the sight, and a fresh hit can reset its timer.
        const auto& gun = game.gun;
        const bool fired = std::exchange(lastShot, gun.serial) != gun.serial;
        const bool hit = std::exchange(lastHit, gun.hitSerial) != gun.hitSerial;
        const bool live = !paused && Track::loudness > 0.f;
        if (live && flying && fired && gun.serial) {
            const auto& plane = game.pilot.plane;
            const auto& type = skyport::airframe(plane.craft);
            const float reach = 32.f + type.nose + type.tail;
            const float distance = len(gun.muzzle - listener);
            const float gain = master * (1.f - .21f * cabin) * reach / std::max(reach, distance);
            const bool opening = game.seconds - shotTime > 1.7 * Gun::Interval;
            // A little more weight on the first round. Leave room for the tails
            // as the action speeds up and the reports overlap.
            const float tune = FMath::FRandRange(.966f, 1.034f) * (opening ? .98f : 1.035f);
            const float air = lerp(18000.f, 1200.f, smooth(reach, 440.f, distance));
            report(plane, gun).hit(.86f, gain * (opening ? .555f : .49f), tune, std::min(air, lerp(18000.f, 5400.f, cabin)));
            shotTime = game.seconds;
        }
        if (live && flying && hit && gun.hitSerial) {
            const float far = smooth(30.f, Gun::Range, len(gun.contact - listener));
            const float gain = master * (1.f - .22f * far);
            if (gun.disabled) disableMarker.hit(.5f, .40f * gain);
            else hitMarker.hit(.5f, .31f * gain, FMath::FRandRange(.965f, 1.045f));
        }

        // Only the nearest new report in a volley. Friends use the same banks
        // through spatial voices, with the crack falling away before the body.
        const Race::Rival* nearest = nullptr;
        float distance = Gun::Range;
        for (std::size_t i = 0; i < game.race.rivals.size(); ++i) {
            const auto& rival = game.race.rivals[i];
            if (std::exchange(remoteShots[i], rival.gun.serial) == rival.gun.serial || !live ||
                !rival.gun.serial || rival.out() != Mode::Plane || rival.gun.flash <= 0.f) continue;
            const float range = len(rival.gun.muzzle - listener);
            if (range < distance) {
                distance = range;
                nearest = &rival;
            }
        }
        if (!nearest || game.seconds - incomingTime < .065) return;
        incomingTime = game.seconds;
        const float far = smooth(25.f, 720.f, distance);
        const float gain = master * (1.f - .46f * cabin) * (64.f / std::max(64.f, distance)) * smooth(Gun::Range, 800.f, distance);
        Track& voice = incoming[nextIncoming++ % incoming.size()];
        voice.source(report(nearest->pilot.plane, nearest->gun).samples(), 0);
        voice.place(nearest->gun.muzzle, 0, 0);
        voice.hit(.68f, .34f * gain, 1.f - .12f * far, lerp(11500.f, 760.f, std::sqrt(far)) * (1.f - .53f * cabin));
    }

    void updatePilot(const Game& game, float dt, float outside, float cutoff, bool changed) {
        using skyport::Craft;
        const auto& pilot = game.pilot;
        const auto& plane = pilot.plane;
        const Craft craft = plane.craft;
        const auto& type = skyport::airframe(craft);
        const auto kind = type.engine;
        const bool electric = kind == skyport::Engine::Ion, burning = kind == skyport::Engine::Jet;
        const bool piston = kind == skyport::Engine::Piston, turboprop = kind == skyport::Engine::Turboprop, fan = kind == skyport::Engine::Fan;
        const bool rotor = skyport::rotorcraft(craft), drone = skyport::drone(craft);
        const bool ion = craft == Craft::Sundog;
        const Tone motor = toneOf(craft);
        if (craft != voiced) {
            const bool quiet = signature.release(master, dt), still = airscrew.release(master, dt);
            if (quiet && still) {
                if (rotor) voiced = craft;
                else voicePlane(craft, motor);
            }
            changed = true;
        }
        // The bigger the plane, the deeper its engines.
        const float size = std::max(.5f * (type.nose + type.tail), type.halfSpan);
        const float tune = craft == Craft::F15 ? .91f : craft == Craft::F16 ? 1.09f : craft == Craft::F35 ? .96f :
                           craft == Craft::Scythe ? 1.13f : craft == Craft::Nacre ? .83f : ion ? 1.19f : craft == Craft::F22 ? 1.f :
                           craft == Craft::SR71 ? .8f : craft == Craft::Umbra ? .74f : craft == Craft::A10 ? 1.22f : clamp(1.28f - .021f * size, .66f, 1.27f);
        // Upright on its engines a plane needs most of them whatever the lever says.
        const float lift = pilot.grounded ? 0.f : smooth(.2f, 1.2f, plane.tilt);
        const float power = rotor ? rotorDemand(pilot) : std::max(sat(plane.power), lift * clamp(.38f + .22f * pilot.load, .4f, .85f));
        const float burner = smooth(.9f, 1.f, power);
        const float pace = plane.speed / type.top;
        const bool impact = pilot.impact > 0.f, disabled = plane.damage >= 1.f;
        if (changed) {
            shaftSpeed = power;
            flame = burner;
            airborneTime = 0.f;
            crashed = false;
            lastStow = plane.stow;
            rolling = 0.f;
        }
        if (!paused) {
            // The air keeps a screw turning when the gas is cut.
            const float windmill = piston && !pilot.grounded ? .62f * smooth(.1f, .75f, pace) : 0.f;
            const float target = impact || disabled ? 0.f : std::max(power, windmill);
            const float quick = electric ? 9.f : piston ? 3.2f : fan ? 2.1f : 4.7f;
            const float response = target > shaftSpeed ? quick * lerp(1.f, .72f, sat(size / 40.f)) : electric ? 9.f : 2.5f;
            shaftSpeed = damp(shaftSpeed, target, drone ? 16.f : response, dt);
            flame = damp(flame, burner, 2.4f, dt);
            const float level = master * (1.f - .3f * cabin);
            // A plane put back on its pad starts the count anew, which is no boom.
            if (pilot.wake.boom < lastBoom && pilot.wake.boom < .5f) barrier.hit(1.f, .52f * level, lerp(1.2f, .92f, sat(size / 30.f)));
            lastBoom = pilot.wake.boom;
            if (impact && !crashed) {
                const float blow = lerp(.3f, 1.f, pilot.wake.force);
                const bool water = pilot.sinking(*game.city);
                planeCrash.hit(1.f, (water ? .34f : .62f) * blow * master, FMath::FRandRange(.87f, 1.06f) * (water ? .8f : 1.f));
                if (water) post.hit(1.f, .55f * blow * master);
                else if (pilot.wrecked(*game.city)) blowout.hit(1.f, .5f * master, .8f);
            }
            if (!impact && pilot.grounded && airborneTime > .25f) {
                const float sink = smooth(.3f, 5.f, sinkRate);
                if (waterAt(plane.p.xy())) {
                    chassis.hit(.3f + .7f * sink, .40f * level);
                    post.hit(.4f + .6f * sink, .30f * level);
                } else if (!rotor && plane.speed > 12.f)
                    wheelsDown.hit(.22f + .56f * sink + .22f * sat(plane.speed / 95.f), .44f * level, FMath::FRandRange(.94f, 1.08f) * lerp(1.14f, .84f, sat(size / 34.f)));
                else chassis.hit(.2f + .6f * sink, (drone ? .17f : .34f) * level, drone ? 1.48f : 1.f);
            }
            // The gear locks at either end. Light planes keep theirs out.
            const float stow = std::exchange(lastStow, plane.stow);
            if (!rotor && !impact && stow != plane.stow && std::abs(stow - plane.stow) < .3f && (plane.stow == 0.f || plane.stow == 1.f) && type.top > 125.f)
                chassis.hit(.3f, .20f * master * (1.f - .1f * cabin), lerp(1.1f, .9f, sat(size / 34.f)));
            airborneTime = pilot.grounded || impact ? 0.f : airborneTime + dt;
            sinkRate = -plane.velocity.z;
            crashed = impact;
        }

        const float speed = plane.speed;
        const float fast = smooth(32.f, 370.f, speed);
        const float low = 1.f - smooth(Shelf + 10.f, Shelf + 260.f, plane.p.z);
        shore = damp(shore, low > 0.f ? waterfront(plane.p.xy()) : 0.f, 5.f, dt);
        harbor.loop((.035f + .11f * shore) * low * outside, 1.f, master, dt, cutoff);
        rain.loop(.14f * std::sqrt(game.weather.rain) * outside, 1.f + .12f * fast, master, dt, cutoff);

        const float live = impact ? 0.f : 1.f;
        // Make room for the crack of each round, leaving the wind audible as
        // the aircraft falls with a disabled engine.
        const float firing = smooth(.29f, Gun::Interval, float(game.seconds - shotTime));
        const float running = disabled ? 0.f : live * (1.f - .27f * firing);
        const float filter = lerp(18000.f, 2300.f, cabin);
        if (rotor) {
            for (Track* track : {&fanTwo, &nitro, &inverter, &howl, &buffet, &runway}) track->release(master, dt);
            const float gain = running * (1.f - .32f * cabin);
            if (drone) {
                for (Track* track : {&blades, &turbine, &fanOne}) track->release(master, dt);
                rotors(pilot, motors, opposing, shaftSpeed, 1.f, gain, filter, dt);
            } else {
                for (Track* track : {&motors, &opposing}) track->release(master, dt);
                rotors(pilot, blades, turbine, shaftSpeed, 1.f, gain, filter, dt);
                fanOne.loop(gain * (.048f + .085f * power), (.82f + .49f * shaftSpeed) * std::sqrt(tune), master, dt, filter);
            }
            const float rush = smooth(2.f, .95f * type.top, len(plane.velocity));
            slipstream.loop(live * (.035f * shaftSpeed + .22f * rush) * outside, .71f + .48f * rush, master, dt, cutoff);
            return;
        }
        for (Track* track : {&blades, &motors, &opposing}) track->release(master, dt);
        const bool paired = !piston && fittings(craft).jets[0].y != 0.f;
        // Ahead of the intakes the whine carries over the exhaust. Pitching across the
        // airstream reduces the ram air reaching the fan, even at constant throttle.
        const V3 axis = plane.frame().x;
        const float forward = smooth(-.75f, .85f, dot(axis, unit(game.camera().p - plane.p)));
        const float ram = sat(dot(axis, plane.velocity) / 350.f);
        const float own = craft == voiced ? running : 0.f;
        // The boom drowns the engines for a moment.
        const float engine = master * (1.f - .32f * cabin) * (1.f - .1f * burner) * lerp(.4f, 1.f, smooth(.1f, 1.1f, pilot.wake.boom));
        const float core = (.115f + .19f * power + .085f * shaftSpeed) * (electric ? .5f : piston ? 0.f : turboprop ? .22f : fan ? .86f : 1.f) *
                           (1.f - .26f * forward);
        turbine.loop(running * core, (.76f + .32f * shaftSpeed) * std::sqrt(tune), engine, dt, filter);
        // Let the two shafts beat and draw closer as they spin up.
        const float rate = tune * (.66f + .84f * shaftSpeed + .035f * ram);
        const float fanGain = running * (.08f + .145f * shaftSpeed) * (paired ? .68f : 1.f) *
                              (electric ? .4f : piston ? 0.f : turboprop ? .7f : craft == Craft::A10 ? 1.7f : fan ? 1.15f : 1.f) * (.86f + .36f * forward);
        fanOne.loop(fanGain, rate, engine, dt, filter);
        fanTwo.loop(paired ? fanGain : 0.f, rate * (1.012f - .008f * shaftSpeed), engine, dt, filter);
        inverter.loop(electric ? running * (.06f + .11f * shaftSpeed + (ion ? .085f : .035f) * burner) : 0.f,
                      rate * (ion ? 1.08f : .89f), engine, dt, cutoff);
        nitro.loop(running * burner * (electric ? .10f : burning ? .11f : 0.f), tune * (.81f + .22f * power), engine, dt, filter);

        if (motor.revs > 0.f) {
            // It runs ahead in a dive and labours in a pull.
            const float strain = .035f * smooth(2.f, 7.f, std::abs(pilot.load)) - .09f * smooth(.75f, 1.3f, pace);
            const float turning = (piston ? .25f + .75f * shaftSpeed : .74f + .26f * smooth(0.f, .35f, shaftSpeed)) * (1.f - strain);
            const float bite = turning * turning * (.4f + .6f * power);
            airscrew.loop(own * (piston ? .03f + .26f * bite : .07f + .45f * bite), motor.full * turning, engine, dt,
                          std::min(filter, lerp(2600.f, 17900.f, turning * turning)));
            // Off the gas an engine only mutters. Its exhaust opens up at once, the crank follows.
            if (piston) signature.loop(own * (.13f + .05f * turning + .13f * power), motor.full * turning, engine, dt,
                                       std::min(filter, lerp(4200.f, 17900.f, power)));
        } else if (electric) {
            signature.loop(own * (.07f + .16f * shaftSpeed + .05f * burner), motor.full * (.58f + .42f * shaftSpeed + .06f * ram), engine, dt, filter);
        } else if (fan) {
            // Only near full power do the tips of the fan pass the speed of sound.
            signature.loop(own * (craft == Craft::B2 ? .08f : craft == Craft::Solace ? .17f : .27f) * (1.f - .45f * cabin) * smooth(.6f, .96f, shaftSpeed) * (.8f + .5f * forward),
                           motor.full * (.5f + .5f * shaftSpeed), engine, dt, filter);
        } else {
            // It lights with a thump and then settles.
            signature.loop(own * burner * (.17f + .14f * sat(burner - flame)), motor.full * std::sqrt(tune) * (.86f + .14f * flame), engine, dt, filter);
        }

        const float pull = smooth(.2f, .95f, std::abs(pilot.load) / type.pull);
        const float drag = .07f * (1.f - plane.stow) + .06f * plane.surfaces.brake + .13f * pull;
        const float rush = smooth(6.f, std::min(86.f, .8f * type.top), speed) * (.16f + drag + .20f * fast) + .06f * lift;
        slipstream.loop(live * rush * outside, .76f + .55f * fast + .13f * pull, master, dt, cutoff);
        howl.loop(piston ? live * .15f * smooth(.8f, 1.2f, pace) * smooth(.12f, .5f, -plane.velocity.z / std::max(1.f, speed)) * outside : 0.f,
                  .62f + .62f * pace, master, dt, cutoff);
        // The wing starts to shake a little before it lets go, and at the end of a hard pull.
        const float shake = pilot.grounded || plane.tilt > .2f ? 0.f :
            std::max({pilot.stall ? 1.f : 0.f, .7f * plane.stow * smooth(1.f, .84f, speed / type.rotate), .4f * smooth(.82f, 1.05f, std::abs(pilot.load) / type.pull)});
        buffet.loop(live * .30f * shake, .84f + .3f * smooth(40.f, 160.f, speed), master, dt, lerp(cutoff, 2600.f, cabin));
        // The runway rumble recedes as the wheels clear the ground. Floats hiss along instead.
        if (pilot.grounded) afloat = waterAt(plane.p.xy());
        rolling = damp(rolling, pilot.grounded ? smooth(1.f, afloat ? 24.f : 56.f, speed) : 0.f, 9.f, dt);
        runway.loop(live * (afloat ? .24f : .18f) * rolling, (afloat ? .9f : .56f) + .29f * rolling, master, dt, afloat ? std::min(cutoff, 5200.f) : 480.f);
    }

public:
    explicit DriveAudio(AActor* owner) {
        UWorld* world = IsValid(owner) ? owner->GetWorld() : nullptr;
        if (!world || !world->AllowAudioPlayback()) return;
        device = world->GetAudioDevice();
        if (!device.IsValid()) return;
        tunnel.Reset(NewObject<UReverbEffect>());
        tunnel->DecayTime = 1.2f;
        for (int i = 0; i < int(engines.size()); ++i)
            engines[i] = synth::roadEngine(Model(int(Model::Civic) + i));
        lowEngine.bind(owner, Track::samples(engines.front().low), false, 0, true);
        highEngine.bind(owner, Track::samples(engines.front().high), false, 0, true);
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
        torqueBed.load(owner,TEXT("Torque.wav"));
        ten.load(owner,TEXT("Ten.wav"));
        six.load(owner,TEXT("Six.wav"));
        twin.load(owner,TEXT("Twin.wav"));
        four.load(owner,TEXT("Four.wav"));
        straight.load(owner,TEXT("Straight.wav"));
        induction.load(owner,TEXT("Induction.wav"));
        headers.load(owner,TEXT("Headers.wav"));
        growl.load(owner,TEXT("Growl.wav"));
        field.load(owner,TEXT("Field.wav"));
        grid.load(owner,TEXT("Grid.wav"),false);
        go.load(owner,TEXT("Go.wav"),false);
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
        for (Track& voice : others) voice.bind(owner, crunch.samples(), true, 0);
        roar.bind(owner, jet.samples(), true, 0);
        thunder.bind(owner, rumble.samples(), true, 0);
        nitro.make(owner, synth::nitro());
        compressor.make(owner, synth::compressor(false));
        inverter.make(owner, synth::compressor(true));
        turbine.make(owner, synth::turbine());
        fanOne.make(owner, synth::intakeFan());
        fanTwo.bind(owner, fanOne.samples(), false, BytesPerSecond / 5);
        blades.make(owner, synth::bladeSlap());
        motors.make(owner, synth::droneMotors());
        opposing.bind(owner, motors.samples(), false, BytesPerSecond / 5);
        distantRotor.bind(owner, blades.samples(), true, BytesPerSecond / 3);
        distantDrive.bind(owner, turbine.samples(), true, BytesPerSecond);
        for (std::size_t family = 0; family < shots.size(); ++family) {
            auto& bank = shots[family];
            for (std::size_t i = 0; i < bank.size(); ++i) {
                const auto seed = 0x5d9c3u + 7919u * std::uint32_t(family * bank.size() + i);
                bank[i].make(owner, synth::gunshot(skyport::Family(family), seed));
            }
        }
        for (Track& voice : incoming) voice.bind(owner, shots.front().front().samples(), true, 0);
        hitMarker.make(owner, synth::hitMarker(false));
        disableMarker.make(owner, synth::hitMarker(true));
        slipstream.make(owner, synth::slipstream());
        runway.bind(owner, slipstream.samples(), false, BytesPerSecond * 2);
        for (Track* track : {&airscrew, &signature}) track->bind(owner, slipstream.samples(), false, 0);
        howl.make(owner, synth::howl());
        buffet.make(owner, synth::buffet());
        touchdown.make(owner, synth::groundStrike(false));
        planeCrash.make(owner, synth::groundStrike(true));
        barrier.make(owner, synth::sonicBoom());
        wheelsDown.make(owner, synth::wheelsDown());
        gust.make(owner, synth::gust(), true);
        shutter.make(owner, synth::shutter(), true);
        ahead.make(owner, synth::ahead());
        behind.make(owner, synth::behind());
        finalLap.make(owner, synth::finalLap());
        launch.make(owner, synth::launch());
        triumph.make(owner, synth::triumph());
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
        Track::loudness = game.music.cars * game.music.cars; // Even steps to the ear.
        // Both clocks advance together, so only a new start moves their difference.
        const Race& event = game.race;
        const double start = game.seconds - event.elapsed;
        const bool started = event.active && !game.frozen() && start > raceStart + .5 * FixedDt;
        const bool switched = riding != game.mode();
        const bool changed = started || model != v.model || switched;
        if (paused && game.frozen() && master == 0.f && !changed) return;
        riding = game.mode();
        flying = riding == Mode::Plane;
        const bool away = riding != Mode::Road;
        const City& city = *game.city;
        const float depth = away ? 0.f : city.tunnelDepth(v.p, v.road);
        acoustics(depth);
        if (!away && (switched || model != v.model) && (everyday(model) || everyday(v.model))) {
            for (Track* track : roadLoops()) track->release(0.f, dt);
            for (Track* track : {&nitro,&compressor,&inverter}) track->release(0.f, dt);
        }
        if (switched) {
            // Park the old voices once. The burner and inverter serve both sets of engines.
            for (Track* track : {&nitro,&inverter}) track->release(0.f, dt);
            if (away) {
                for (Track* track : roadLoops()) track->release(0.f, dt);
                for (Track* track : {&compressor,&gust,&wind}) track->release(0.f, dt);
                for (Track& voice : traffic) voice.release(0.f, dt);
                assigned.fill(0);
            }
            if (!flying) {
                for (Track* track : {&turbine,&fanOne,&fanTwo,&airscrew,&signature,&howl,&buffet,&slipstream,&runway,
                                     &blades,&motors,&opposing}) track->release(0.f, dt);
            }
        }
        if (changed || (!paused && game.frozen())) {
            for (Track* track : {&tap,&chassis,&crunch,&wreck,&post,&glassBreak,&blowout,
                                 &suspension,&shift,&blip,&overrun,&bypass,&grid,&go,
                                 &ahead,&behind,&finalLap,&launch,&triumph,&touchdown,&planeCrash,&barrier,&wheelsDown})
                track->silenceHit();
            for (Track& voice : others) voice.silenceHit();
            for (auto& bank : shots) for (Track& shot : bank) shot.silenceHit();
            for (Track& voice : incoming) voice.silenceHit();
            hitMarker.silenceHit();
            disableMarker.silenceHit();
            shotTime = incomingTime = -1;
            shifting = false;
            moving = false;
            suspensionDelay = 0.f;
        }
        model = v.model;
        paused = game.frozen();
        master = approach(master, paused ? 0.f : 1.f, dt / (paused ? .08f : .15f));
        bool crossed = false;
        if (!away && event.active && !paused) {
            raceStart = start;
            const float left = (event.launch() - event.elapsed) / event.beat();
            const int first = std::max(3, int(event.launch()));
            if (started) {
                countdown = first + 1;
                released = caught = 0;
                ended = false;
            }
            // Match the numeral on screen. The fade in from the menu must not
            // soften the first cue, and half strength is the recorded pitch.
            const int beat = left > 0.f ? int(std::ceil(left)) : 0;
            if (beat < countdown) {
                if (beat) grid.hit(.5f, .85f);
                else if (left > -.5f) launch.hit(.5f, .85f);
                countdown = beat;
            }
            // A lower tone sends off every opponent in a chase, and closes any event.
            const float leave = event.headStart() - event.launch();
            const int out = event.tag() && event.elapsed >= leave ? event.mode == Race::Mode::Escape ? event.pack : 1 : 0;
            if (out > released) go.hit(.3f, .6f);
            if (event.caught > caught) go.hit(.45f, 1.25f);
            released = out;
            caught = event.caught;
            crossed = event.finished() && !std::exchange(ended, event.finished());
        }
        if (!away && !paused) moments(game, crossed);
        // Hold the engines back under the countdown, then open up off the line.
        const float duck = event.active ? lerp(.7f, 1.f, smooth(.25f, .9f, event.elapsed - event.launch())) *
                                          lerp(1.f, .4f, smooth(Race::Leave, Race::Results, event.over)) : 1.f;
        const bool enclosed = flying ? game.showPlane() && game.lastView == View::Cockpit && !game.previewing() && game.camera().hideCar
                                     : !away && !s.bike && game.cockpitView();
        cabin = approach(cabin, enclosed ? 1.f : 0.f, dt / .18f);
        const float outside = 1.f - .5f * cabin;
        const float cutoff = lerp(18000.f, 4000.f, cabin);
        if (!flying) updateTraffic(game, dt, outside * duck, cutoff, changed);
        updateAircraft(game, dt, flying ? .55f * outside : outside, cutoff);
        updateDoors(game, dt, outside, cutoff);
        if (flying) {
            updatePilot(game, dt, outside, cutoff, switched);
            return;
        }
        if (away) {
            updateBoat(game, dt, outside, cutoff, switched);
            return;
        }
        const float speed = len(v.velocity.xy());
        impacts(game, dt, speed, cutoff, changed);
        // Out of gear before GO the revs alone tell what the foot does.
        const bool waiting = event.active && event.elapsed < event.launch();
        drivetrain(v, s, waiting ? (v.rpm - s.idle) / (.6f * s.redline) : v.accelDemand, dt, duck, changed);

        float weight = 0.f, scrub = 0.f, compression = 0.f;
        for (std::size_t i = 0; i < v.wheels.size(); ++i) {
            const Wheel& wheel = v.wheels[i];
            const float before = std::exchange(previousTravel[i], wheel.travel);
            if (!wheel.contact || wheel.load <= 0.f) continue;
            if (wheel.travel > .055f || before < -.020f)
                compression = std::max(compression, (wheel.travel - before) / std::max(dt, FixedDt));
            const float share = wheel.load / (s.mass * Gravity);
            // Rolling tires always slip a little. At speed only the last part before the grip ends may squeal, as a warning.
            const float slip = (std::hypot(wheel.slip, wheel.slide) - .035f * smooth(10.f, 30.f, speed)) * std::max(1.f, speed);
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
        const float tread = (.22f + .22f * pace) * roll * outside * lerp(.7f, 1.f, wet);
        const float tireCutoff = lerp(lerp(2200.f, 1500.f, cabin), cutoff, wet);
        tires.loop(tread, .73f + .56f * pace + .24f * fast, master, dt, tireCutoff);
        // A low scrub on turn-in opens into the full squeal as the contact patch lets go.
        const float squeal = smooth(.12f, .72f, slide);
        skid.loop(.31f * slide * (1.f - .28f * cabin), .82f + .2f * pace + .13f * squeal, master, dt,
                  lerp(1700.f, 12000.f, squeal) * (1.f - .32f * cabin));

        const Deck deck = std::size_t(v.road) < city.roads.size() ? city.roads[v.road].deck : Deck::Ground;
        const bool bridge = deck == Deck::HighBridge || deck == Deck::LowBridge;
        const float exposure = bridge ? 1.4f : lerp(1.f, .25f, interior);
        const float rush = std::min(.7f, lerp(.115f,.55f,smooth(20.f,85.f,speed)) * smooth(5.f,45.f,speed) * (s.bike ? 1.58f : 1.f)) * outside;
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

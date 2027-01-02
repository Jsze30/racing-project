#include "Host/NSPlayback.h"

#if !UE_BUILD_SHIPPING
#include "Drive/NSTour.h"
#include "CoreGlobals.h"
#include "DynamicRHI.h"
#include "HAL/PlatformAtomics.h"
#include "Misc/App.h"
#include "RHICommandList.h"
#include "RenderTimer.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/DefaultValueHelper.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

#if UE_BUILD_DEVELOPMENT && UE_GAME
#include "Audio.h"
#include "AudioDevice.h"
#include "AudioMixerDevice.h"
#include "AudioMixerPlatformNonRealtime.h"
#include "AudioThread.h"
#include "ISubmixBufferListener.h"
#include "SampleBuffer.h"
#endif

namespace night::host {
namespace {

int parseMinuteOfDay(const FString& value) {
    if (value.Len() != 5 || value[2] != ':') return -1;
    for (int i : {0, 1, 3, 4})
        if (value[i] < '0' || value[i] > '9') return -1;
    const int hour = 10 * (value[0] - '0') + (value[1] - '0');
    const int minute = 10 * (value[3] - '0') + (value[4] - '0');
    return hour < 24 && minute < 60 ? hour * 60 + minute : -1;
}

int32 parsePace(const FString& value) {
    int32 kmh = 0;
    for (TCHAR ch : value) {
        if (ch < '0' || ch > '9') return 0;
        kmh = kmh * 10 + (ch - '0');
        if (kmh > 350) return 0;
    }
    return kmh >= 10 ? kmh : 0;
}

constexpr const TCHAR* weatherTokens[] = {
    TEXT("Clear"), TEXT("Cloudy"), TEXT("Drizzle"), TEXT("Rain"), TEXT("AfterRain")
};

bool configureDrive(Game& game, const TCHAR* args, int32& pace) {
    bool weatherFixed = game.weather.fixed;
    // Read whole switches so empty values and trailing separators cannot be skipped.
    FString token;
    while (*args) {
        FParse::Token(args, token, false);
        FString key, value;
        if (!token.Split(TEXT("="), &key, &value)) key = token;
        if (key == TEXT("-NightTime")) {
            const int minute = parseMinuteOfDay(value);
            if (minute < 0) {
                UE_LOG(LogTemp, Error, TEXT("NightDrive requires -NightTime=HH:MM from 00:00 through 23:59"));
                return false;
            }
            game.setMinuteOfDay(minute);
        } else if (key == TEXT("-NightFixed") || key == TEXT("-NightWeatherFixed")) {
            if (value != TEXT("0") && value != TEXT("1")) {
                UE_LOG(LogTemp, Error, TEXT("NightDrive requires %s=0 or %s=1"), *key, *key);
                return false;
            }
            if (key == TEXT("-NightFixed")) game.timeFixed = value == TEXT("1");
            else weatherFixed = value == TEXT("1");
        } else if (key == TEXT("-NightWeather")) {
            int32 preset = 0;
            while (preset < int32(UE_ARRAY_COUNT(weatherTokens)) &&
                   !value.Equals(weatherTokens[preset], ESearchCase::IgnoreCase)) ++preset;
            if (preset == int32(UE_ARRAY_COUNT(weatherTokens))) {
                UE_LOG(LogTemp, Error, TEXT("NightDrive requires -NightWeather=Clear, Cloudy, Drizzle, Rain or AfterRain"));
                return false;
            }
            game.weather.choose(preset);
        } else if (key == TEXT("-NightPace")) {
            pace = parsePace(value);
            if (!pace) {
                UE_LOG(LogTemp, Error, TEXT("NightDrive requires -NightPace to be an integer from 10 to 350 km/h"));
                return false;
            }
        }
    }
    game.weather.fixed = weatherFixed;
    return true;
}

FString timeStatus(const Game& game) {
    const int minute = game.minuteOfDay();
    return FString::Printf(TEXT("localTime=%02d:%02d fixed=%d"), minute / 60, minute % 60, int32(game.timeFixed));
}

bool readInput(const FString& path, TArray<Controls>& inputs) {
    TArray<FString> lines, fields;
    const FString file = FPaths::IsRelative(path) ? FPaths::ProjectSavedDir() / TEXT("Inputs") / path : path;
    if (!FFileHelper::LoadFileToStringArray(lines, *file) || lines.IsEmpty()) {
        UE_LOG(LogTemp, Error, TEXT("NightDrive cannot read controls from %s. Place the CSV under %s/Inputs."),
               *file, *FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()));
        return false;
    }
    inputs.Reserve(lines.Num());
    for (const FString& line : lines) {
        Controls c;
        bool keyboard = false;
        const int32 n = line.ParseIntoArray(fields, TEXT(","), false);
        // Handbrake, nitro, keyboard and reset may follow, each 0 or 1.
        bool valid = n >= 3 && n <= 7 &&
            FDefaultValueHelper::ParseFloat(fields[0], c.steer) && std::abs(c.steer) <= 1 &&
            FDefaultValueHelper::ParseFloat(fields[1], c.throttle) && c.throttle >= 0 && c.throttle <= 1 &&
            FDefaultValueHelper::ParseFloat(fields[2], c.brake) && c.brake >= 0 && c.brake <= 1;
        bool* const held[] = {&c.handbrake, &c.nitro, &keyboard, &c.reset};
        for (int32 i = 3; valid && i < n; ++i) {
            *held[i-3] = fields[i] == TEXT("1");
            valid = *held[i-3] || fields[i] == TEXT("0");
        }
        if (!valid) {
            UE_LOG(LogTemp, Error, TEXT("NightDrive invalid controls on row %d of %s"), inputs.Num()+1, *path);
            return false;
        }
        c.directional = keyboard && (c.throttle > 0 || c.brake > 0);
        c.analog = !keyboard;
        inputs.Add(c);
    }
    return true;
}

// Follow the course to the finish, braking for each turn.
Controls lap(const Game& game, int32 pace) {
    const Vehicle& v = game.player;
    const Course& course = game.city->courses[game.race.course];
    const float speed = std::max(0.f, v.speed()), reach = 6.f + .45f * speed;
    const float s = game.race.player.distance - float(game.race.player.splits.size()) * course.length();
    float target = pace ? pace / 3.6f : 50.f;
    for (const auto& turn : course.turns)
        if (turn.s > s - 3 && turn.s < s + 160)
            target = std::min(target, std::sqrt(.8f*turn.speed*turn.speed + 14.f*std::max(0.f, turn.s-s-6)));
    Controls c;
    c.analog = true;
    const float error = wrapAngle(heading((course.at(s+reach).p - v.p).xy()) - v.yaw);
    c.steer = clamp(2.4f*error - .08f*v.yawRate, -1, 1);
    c.throttle = clamp((target-speed) * .35f, 0, 1);
    c.brake = sat((speed-target-1.f) * .25f);
    return c;
}

// Aim ahead on the player's lane. Leave traction, grade, traffic and collisions to Game.
Controls drive(const Game& game, int laneIndex, int32 pace) {
    if (game.race.active && !game.race.craft && !game.race.tag()) return lap(game, pace);
    const Vehicle& v = game.player;
    const City& city = *game.city;
    const Hit hit = city.sample(v.p, v.road);
    Controls c;
    if (!hit.valid()) return c;
    const Road& road = city.roads[hit.road];
    const float speed = std::max(0.f, v.speed());
    const float alignment = dot(dir(v.yaw), hit.tangent.xy());
    const float sign = alignment >= 0 ? 1.f : -1.f;
    const float reach = 6.f + .65f * speed;
    const float station = hit.s + sign * reach;
    const float s = clamp(station, 0, road.length());
    // Continue the tangent across short junction gaps. Start centered on the garage apron.
    const bool apron = hit.road == city.garage.road;
    // Leave the rider room to lean toward the outside rail on narrow viaducts.
    float offset = apron ? 0.f : road.laneOffset(laneIndex);
    if (spec(v.model).bike && laneIndex > 0 && road.deck == Deck::Viaduct)
        offset = std::min(offset, road.halfWidth - 2.25f);
    const V3 aim = road.surface(s, sign * offset) + road.tangent(s) * (station-s);
    const float curve = 2.f * cross(dir(v.yaw), (aim-v.p).xy()) / (reach*reach);
    const float gain = spec(v.model).bike ? std::max(3.f, speed*speed / Gravity) : 5.f + .03f*speed*speed;
    const float target = pace ? pace / 3.6f : (apron ? 7.f : std::min(road.limit, 25.f));
    c.analog = true;
    // A crossing street can briefly be the nearest centerline.
    if (std::abs(alignment) > .7f) c.steer = clamp(curve * gain, -1, 1);
    c.throttle = clamp((target-speed) * .16f, 0, pace ? 1.f : .8f);
    c.brake = sat((speed-target-1.f) * .2f);
    return c;
}

#if UE_BUILD_DEVELOPMENT && UE_GAME
// One stereo buffer per drive. Audio advances only on completed simulation frames.
struct DriveMix final : ISubmixBufferListener {
    static constexpr int32 seconds = 30;
    const int32 rate;
    TArray<float> samples;

    explicit DriveMix(int32 sampleRate) : rate(sampleRate) { samples.Reserve(2 * rate * seconds); }

    bool IsRenderingAudio() const override { return true; }
    const FString& GetListenerName() const override {
        static const FString label = TEXT("NightMix");
        return label;
    }

    void OnNewSubmixBuffer(const USoundSubmix*, float* data, int32 size, int32 channels,
                           int32 sampleRate, double) override {
        if (channels != 2 || sampleRate != rate) return;
        const int32 n = FMath::Min(size, 2 * rate * seconds - samples.Num());
        if (n > 0) samples.Append(data, n - n % 2);
    }

    bool save(const FString& path) const {
        if (samples.IsEmpty()) return false;
        const ::Audio::TSampleBuffer<int16> pcm(samples.GetData(), samples.Num(), 2, rate);
        TArray<uint8> wav;
        SerializeWaveFile(wav, reinterpret_cast<const uint8*>(pcm.GetData()), pcm.GetNumSamples() * sizeof(int16), 2, rate);
        return FFileHelper::SaveArrayToFile(wav, *path);
    }
};
#endif

class DrivePlayback final : public Playback {
    FString name, directory, pending;
    TSet<int32> shots;
    TMultiMap<int32, TPair<FKey, float>> keys;
    TArray<Controls> inputs;
    TArray<float> frameTimes;
    struct Interval {
        uint64 engineFrame, lastGC;
        double wall;
        V3 p;
        int32 completed, road, gate;
        float ms, cap, overshoot, gtLast, gtWaitLast, rhiLatest, gpuLatest;
    };
    Interval worst[10]{};
    Route tour;
    std::vector<int> gates;
    std::vector<float> speeds;
    int station = 0, stalled = 0;
    std::size_t checkpoint = 0;
    int32 fps = 30, warmup = 300, count = 0, index = 0;
    int32 keyHz = 0;
    TMap<int32,V2> cursor;
    TArray<Lens> tripods;
    int32 leadIn = 0;
    int32 laneIndex = 0;
    int32 pace = 0;
    bool movie = false, bitmap = false;
    double started = 0, requested = 0, lastFrame = 0;
    float peakSpeed = 0, peakRoll = 0, peakPitch = 0;

#if UE_BUILD_DEVELOPMENT && UE_GAME
    FAudioDeviceHandle mixDevice;
    ::Audio::FMixerPlatformNonRealtime* mixRenderer = nullptr;
    TSharedPtr<DriveMix, ESPMode::ThreadSafe> mix;

    void finishMix() {
        if (!mix) return;
        mixDevice->UnregisterSubmixBufferListener(mix.ToSharedRef(), mixDevice->GetMainSubmixObject());
        // Unregistration is queued. Drain the last update before reading samples on the game thread.
        FAudioCommandFence fence;
        fence.BeginFence();
        fence.Wait();
        mixRenderer->SetRenderOnRequestOnly(false);
        const FString path = directory / TEXT("Mix.wav");
        if (mix->save(path)) {
            UE_LOG(LogTemp, Display, TEXT("NightMix saved %d stereo frames at %d Hz to %s"),
                   mix->samples.Num() / 2, mix->rate, *path);
        } else {
            UE_LOG(LogTemp, Error, TEXT("NightMix empty or unable to write %s"), *path);
        }
        mix.Reset();
    }
#endif

    Controls followTour(Game& game) {
        const Vehicle& v = game.player;
        const auto& path = tour.line;
        const int next = advanceTour(path, station, v.p);
        stalled = next == station ? stalled+1 : 0;
        station = next;
        if (checkpoint < gates.size() && station >= gates[checkpoint]) {
            ++checkpoint;
            UE_LOG(LogTemp, Display, TEXT("NightDrive tour gate=%d/%d road=%d offset=%.2fm"),
                int32(checkpoint), int32(gates.size()), v.road, len(v.p-path[station]));
        }
        if (stalled > 5*fps || len(v.p-path[station]) > 3 || std::abs(v.p.z-path[station].z) > .5f || v.impact > 0) {
            UE_LOG(LogTemp, Error, TEXT("NightDrive tour interrupted road=%d station=%d speed=%.2fkm/h offset=%.2fm"),
                v.road, station, v.kmh(), len(v.p-path[station]));
            game.requestQuit = true;
            return {};
        }
        if (station+2 >= int(path.size()) && v.kmh() < .5f) {
            UE_LOG(LogTemp, Display, TEXT("NightDrive tour complete at %d gates, %.2fs"), int32(checkpoint), game.seconds);
            count = index;
            return {};
        }
        return driveTour(v, path, speeds, station);
    }

    bool readKeys(const FString& sequence) {
        TArray<FString> strokes, fields;
        sequence.ParseIntoArray(strokes, TEXT(","), false);
        for (const FString& stroke : strokes) {
            const int32 n = stroke.ParseIntoArray(fields, TEXT("."), false);
            int32 start = 0, duration = 1;
            if (n < 2 || n > 4 || !FDefaultValueHelper::ParseInt(fields[0], start) || start < 0 ||
                (n >= 3 && !FDefaultValueHelper::ParseInt(fields[2], duration)) ||
                duration <= 0 || start >= MAX_int32 - duration) return false;
            const FKey key{FName(*fields[1])};
            if (!key.IsValid() || key.IsAxis2D() || key.IsAxis3D()) return false;
            if (key.IsAxis1D()) {
                // Feed the viewport once per frame, before Unreal's axis filtering.
                const bool mouse = key == EKeys::MouseX || key == EKeys::MouseY;
                int32 value = 0;
                if (n != 4 || keyHz != fps || duration > 60*fps || (!mouse && !key.IsGamepadKey()) ||
                    !FDefaultValueHelper::ParseInt(fields[3], value)) return false;
                const int32 limit = mouse ? 8192 : 100;
                if (value < -limit || value > limit) return false;
                for (int32 t = start; t < start + duration; ++t)
                    keys.Add(t, MakeTuple(key, mouse ? float(value) : value*.01f));
            } else {
                if (n == 4) return false;
                keys.Add(start, MakeTuple(key, 1.f));
            }
            keys.Add(start+duration, MakeTuple(key, 0.f));
            count = std::max(count, (start+duration)/(keyHz/fps)+1);
        }
        return !keys.IsEmpty();
    }

    void dispatchKeys(Game& game, uint64 inputStart) {
        UGameViewportClient* viewport = GEngine ? GEngine->GameViewport : nullptr;
        if (!viewport || !viewport->Viewport) {
            UE_LOG(LogTemp, Error, TEXT("NightDrive missing game viewport"));
            game.requestQuit = true;
            return;
        }
        const int32 stride = keyHz / fps;
        for (int32 sub = 0; sub < stride; ++sub) {
            for (auto it = keys.CreateConstKeyIterator(index * stride + sub); it; ++it) {
                const auto& [key, value] = it.Value();
                const auto type = key.IsAxis1D() ? IE_Axis : value != 0 ? IE_Pressed : IE_Released;
                auto event = FInputKeyEventArgs::CreateSimulated(key, type,
                    value, -1, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), false, viewport->Viewport);
                event.EventTimestamp = inputStart + uint64(double(sub) / keyHz / FPlatformTime::GetSecondsPerCycle64() + .5);
                if (type == IE_Axis) {
                    event.DeltaTime = 1.f / fps;
                    viewport->InputAxis(event);
                } else {
                    viewport->InputKey(event);
                }
            }
        }
        if (keys.Contains((index - 2)*stride) || shots.Contains(index)) {
            const Vehicle& v = game.player;
            UE_LOG(LogTemp, Display, TEXT("NightDrive input frame=%d screen=%d view=%d car=%d selection=%d nav=%d quality=%d gear=%d speed=%.2f steer=%.4f yaw=%.2f hud=%d pitch=%.2f"),
                   index, int32(game.screen), int32(game.view), int32(v.model)+1, game.selection,
                   game.nav.destination, int32(game.quality), v.gear, v.kmh(), game.filtered.steer,
                   degrees(game.camera().yaw), int32(game.hud), degrees(game.camera().pitch));
        }
    }

    void recordInterval(const Vehicle& v, double now) {
        const float ms = float(1000*(now-lastFrame));
        const int32 previous = frameTimes.Add(ms);
        constexpr int32 limit = UE_ARRAY_COUNT(worst);
        if (previous >= limit && ms <= worst[limit-1].ms) return;
        int32 i = std::min(previous, limit-1);
        while (i > 0 && ms > worst[i-1].ms) {
            worst[i] = worst[i-1];
            --i;
        }
        // These counters describe the latest available work and may come from different frames.
        const uint32 gpu = RHIGetGPUFrameCycles();
        const int32 rhi = IsRunningRHIInSeparateThread()
            ? FPlatformAtomics::AtomicRead(reinterpret_cast<const volatile int32*>(&GRHIThreadTime)) : 0;
        const double idle = FApp::GetIdleTime();
        worst[i] = {GFrameCounter, GLastGCFrame, now-started, v.p, index, v.road, int32(checkpoint),
                    ms, float(1000*idle), idle > 0 ? float(1000*FApp::GetIdleTimeOvershoot()) : 0.f,
                    FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GGameThreadWaitTime),
                    rhi > 0 ? FPlatformTime::ToMilliseconds(uint32(rhi)) : -1.f,
                    gpu ? FPlatformTime::ToMilliseconds(gpu) : -1.f};
    }

    void sample(const Game& game, double now) {
        const Vehicle& v = game.player;
        if (!index) {
            started = now;
        } else {
            if (!movie && shots.IsEmpty()) recordInterval(v, now);
            peakSpeed = std::max(peakSpeed,v.kmh());
            peakRoll = std::max(peakRoll,std::abs(degrees(v.roll)));
            peakPitch = std::max(peakPitch,std::abs(degrees(v.pitch)));
        }
        lastFrame = now;
        if (index != count) return;
        UE_LOG(LogTemp, Display, TEXT("NightDrive peaks speed=%.2fkm/h roll=%.2fdeg pitch=%.2fdeg emergencyResets=%d"),
               peakSpeed,peakRoll,peakPitch,game.emergencyResets);
        if (frameTimes.IsEmpty()) return;
        frameTimes.Sort();
        const int32 n = frameTimes.Num();
        const float budget = 1000.f / (game.quality == Quality::High ? 60 : 30);
        int32 late = 0;
        for (float ms : frameTimes) late += ms > 1.25f*budget;
        UE_LOG(LogTemp, Display, TEXT("NightDrive render frames=%d fps=%.2f median=%.2fms p95=%.2fms p99=%.2fms max=%.2fms late=%d"),
               n,n/(now-started),frameTimes[n/2],frameTimes[int64(n)*95/100],
               frameTimes[int64(n)*99/100],frameTimes.Last(),int32(late));
        for (const Interval& t : worst) {
            if (!t.completed) break;
            UE_LOG(LogTemp, Display, TEXT("NightDrive interval end=%d ue=%llu wall=%.6fs ms=%.3f gate=%d road=%d xyz=(%.2f,%.2f,%.2f)m capMs=%.3f overMs=%.3f gtLastMs=%.3f gtWaitLastMs=%.3f rhiLatestMs=%.3f gpuLatestMs=%.3f lastGC=%llu"),
                   t.completed, t.engineFrame, t.wall, t.ms, t.gate, t.road, t.p.x, t.p.y, t.p.z,
                   t.cap, t.overshoot, t.gtLast, t.gtWaitLast, t.rhiLatest, t.gpuLatest, t.lastGC);
        }
    }

public:
#if UE_BUILD_DEVELOPMENT && UE_GAME
    ~DrivePlayback() override { finishMix(); }
#endif
    bool usePlayerInput() const override { return !keys.IsEmpty() && warmup == 0 && leadIn == 0 && index >= inputs.Num(); }

    bool configure(Game& game, const FString& scenario) {
        name = scenario.ToLower();
        const TCHAR* args = FCommandLine::Get();
        if (!configureDrive(game, args, pace)) return false;
        auto number = [args](const TCHAR* key, int32& value) {
            FString raw;
            return !FParse::Value(args, key, raw) || FDefaultValueHelper::ParseInt(*raw, value);
        };
        int32 density=name==TEXT("race") ? int32(Traffic::Density::Off) : int32(game.traffic.density);
        if (!number(TEXT("-NightTraffic="),density) || density<0 || density>=int32(Game::densities.size())) return false;
        if (name == TEXT("race")) game.race.traffic=Traffic::Density(density);
        else game.setTraffic(Traffic::Density(density));
        Spawn spawn = game.city->garage;
        auto lane = [&](V3 point, bool forward) {
            const Hit hit = game.city->sample(point);
            return laneSpawn(*game.city, hit.road, hit.s, forward);
        };
        if (name == TEXT("bridge")) spawn = lane({-1080,1348,18}, false);
        else if (name == TEXT("hero")) spawn = lane({-410,1348,17}, true);
        else if (name == TEXT("tunnel")) spawn = lane({-920,0,-15}, true);
        else if (name == TEXT("crown")) spawn = lane({-1740,-420,6}, false);
        else if (name == TEXT("lantern")) spawn = lane({-1790,600,6}, false);
        else if (name == TEXT("highbank")) spawn = lane({-1510,-1462,108}, true);
        else if (name == TEXT("garage")) {
            int32 id=0;
            if (!number(TEXT("-NightGarage="),id) || id<0 || id>=int32(GaragePads.size())) return false;
            spawn=GaragePads[id].parked();
        } else if (name == TEXT("tour")) {
            if (!planTour(*game.city, tour, speeds, gates)) return false;
            game.traffic.decisionClock = 7201.f;
        } else if (name == TEXT("race")) {
            int32 id=0,skill=2;
            if (!number(TEXT("-NightRace="),id) || id<0 || id>=int32(game.city->courses.size()) ||
                !number(TEXT("-NightSkill="),skill) || skill<Race::Off || skill>=int32(Race::levels.size())) return false;
            spawn=game.city->courses[id].pad;
            game.race.skill=skill;
            if (FString folder; FParse::Value(args,TEXT("-NightRecords="),folder)) game.records.open(TCHAR_TO_UTF8(*folder));
        } else if (name == TEXT("launch")) {
            FString value;
            int32 id = -1;
            if (!FParse::Value(args, TEXT("-NightLaunch="), value) ||
                !FDefaultValueHelper::ParseInt(*value,id) || id < 0 || id >= int32(Jumps.size())) return false;
            const Jump& jump = Jumps[id];
            const V3 p = jump.start();
            spawn = {p,heading(jump.direction),game.city->sample(p).road};
        } else if (name == TEXT("road")) {
            int32 id = -1, forward = 1;
            float roadStart = 0;
            FString value;
            if (!FParse::Value(args, TEXT("-NightRoad="), value) ||
                !FDefaultValueHelper::ParseInt(*value,id) || id < 0 || id >= int32(game.city->roads.size())) return false;
            if (FParse::Value(args, TEXT("-NightStation="), value) &&
                (!FDefaultValueHelper::ParseFloat(*value,roadStart) ||
                 !(roadStart >= 0 && roadStart <= game.city->roads[id].length()))) return false;
            if (FParse::Value(args, TEXT("-NightForward="), value) &&
                (!FDefaultValueHelper::ParseInt(*value,forward) || (forward != 0 && forward != 1))) return false;
            const Road& road = game.city->roads[id];
            if (FParse::Value(args, TEXT("-NightLane="), value) &&
                (!FDefaultValueHelper::ParseInt(value,laneIndex) || laneIndex < 0 || laneIndex >= road.lanes))
                return false;
            spawn = laneSpawn(*game.city,id,roadStart,forward != 0);
            if (laneIndex > 0)
                spawn.p = road.surface(roadStart, (forward || road.oneWay ? 1.f : -1.f) * road.laneOffset(laneIndex));
        } else if (name != TEXT("default") && name != TEXT("westquay") &&
                 name != TEXT("atlas") && name != TEXT("pause") && name != TEXT("route")) return false;

        FString vehicle, camera, list, path;
        Model model = game.player.model;
        if (FParse::Value(args, TEXT("-NightVehicle="), vehicle)) {
            // Resolve garage slots before matching word suffixes. In
            // particular, "12" is Relay Zero, while "Vesper 12" is slot 3.
            int32 slot = 0;
            const bool numbered = FDefaultValueHelper::ParseInt(vehicle,slot) && slot>0 && slot<=ModelCount;
            int32 i = numbered ? slot-1 : 0;
            for (; !numbered && i<ModelCount; ++i) {
                const auto title = spec(Model(i)).name;
                const FUTF8ToTCHAR converted(title.data(), int32(title.size()));
                const FString label(converted.Length(), converted.Get());
                int32 space;
                if (vehicle == label ||
                    (label.FindChar(TEXT(' '), space) && (vehicle == label.Left(space) || vehicle == label.Mid(space+1) || label.EndsWith(TEXT(" ") + vehicle)))) break;
            }
            if (i == ModelCount) return false;
            model = Model(i);
        }
        if (FParse::Value(args, TEXT("-NightCamera="), camera)) {
            if (camera == TEXT("cockpit")) game.view = View::Cockpit;
            else if (camera == TEXT("nose")) game.view = View::Nose;
            else if (camera != TEXT("chase")) return false;
        }
        int32 hud = name == TEXT("hero") ? 0 : 1;
        if (!number(TEXT("-NightHUD="), hud) || (hud != 0 && hud != 1) ||
            !number(TEXT("-NightFPS="), fps) || (fps != 30 && fps != 60) ||
            !number(TEXT("-NightWarmup="), warmup) || warmup < 0 ||
            !number(TEXT("-NightLeadIn="), leadIn) || leadIn < 0) return false;
        if (FParse::Value(args, TEXT("-NightInput="), path, false) && !readInput(path, inputs)) return false;
        // Replay pointer coordinates in viewport thousandths. This never moves the system cursor.
        if (FParse::Value(args,TEXT("-NightPointer="),list,false)) {
            TArray<FString> points, fields;
            list.ParseIntoArray(points,TEXT(","),false);
            for (const auto& point : points) {
                int32 frameNumber, x, y;
                if (point.ParseIntoArray(fields,TEXT("."),false)!=3 ||
                    !FDefaultValueHelper::ParseInt(fields[0],frameNumber) || frameNumber<0 ||
                    !FDefaultValueHelper::ParseInt(fields[1],x) || x<0 || x>1000 ||
                    !FDefaultValueHelper::ParseInt(fields[2],y) || y<0 || y>1000) return false;
                cursor.Add(frameNumber,V2{x*.001f,y*.001f});
            }
        }
        // Let the airfield and the airships run on before the first frame, in seconds.
        int32 skip = 0;
        if (!number(TEXT("-NightSkip="), skip) || skip < 0) return false;
        for (int32 i = 0; i < skip*20; ++i) game.airfield.tick({},.05f);
        game.seconds += skip;
        // Stand at fixed views in turn, metres and degrees. Each holds for three seconds and saves its last frame.
        if (FParse::Value(args,TEXT("-NightEyes="),list,false)) {
            TArray<FString> views, fields;
            list.ParseIntoArray(views,TEXT(";"),false);
            for (const auto& view : views) {
                float v[6]{0,0,0,0,0,58};
                const int32 n = view.ParseIntoArray(fields,TEXT(","),false);
                if (n < 5 || n > 6) return false;
                for (int32 i = 0; i < n; ++i)
                    if (!FDefaultValueHelper::ParseFloat(fields[i],v[i])) return false;
                tripods.Add({{v[0],v[1],v[2]},radians(v[3]),radians(v[4]),0,v[5]});
                shots.Add(tripods.Num()*3*fps - 1);
            }
            count = tripods.Num()*3*fps;
        }
        keyHz = fps;
        if (!number(TEXT("-NightKeyHz="),keyHz) || (keyHz != fps && keyHz != 120)) return false;
        if (FParse::Value(args, TEXT("-NightKeys="), list, false) && !readKeys(list)) return false;
        if (!tour.line.empty() && (!inputs.IsEmpty() || !keys.IsEmpty())) return false;
        movie = FParse::Param(args, TEXT("NightMovie"));
        bitmap = FParse::Param(args, TEXT("NightBitmap"));
        if (FParse::Value(args, TEXT("-NightFrames="), list, false)) {
            TArray<FString> frames;
            list.ParseIntoArray(frames, TEXT(","), false);
            for (const FString& item : frames) {
                int32 id;
                if (!FDefaultValueHelper::ParseInt(*item, id) || id < 0 || id >= MAX_int32) return false;
                shots.Add(id);
                count = std::max(count, id+1);
            }
        }
        const int32 required = count;
        if (!inputs.IsEmpty()) count = keys.IsEmpty() ? inputs.Num() : std::max(count, inputs.Num());
        if (!count) count = fps * (!tour.line.empty() ? 7200 : name == TEXT("garage") ? ModelCount + 2 : 8);
        if (!number(TEXT("-NightLength="), count) || count <= 0 ||
            (!inputs.IsEmpty() && keys.IsEmpty() && count > inputs.Num()) || count > MAX_int32/(keyHz/fps)) return false;
        if (count < required) {
            UE_LOG(LogTemp, Error, TEXT("NightLength must be at least %d to include the final key release or requested frame"), required);
            return false;
        }
        directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Captures") / name);
        FString take;
        if (FParse::Value(args, TEXT("-NightTake="), take)) {
            if (take.IsEmpty() || take.Len() > 64) return false;
            for (TCHAR ch : take)
                if (!FChar::IsAlnum(ch) && ch != TEXT('-') && ch != TEXT('_')) return false;
            directory /= take;
        }
        bool capture = movie || !shots.IsEmpty();
#if UE_BUILD_DEVELOPMENT && UE_GAME
        if (FParse::Param(args, TEXT("NightMix"))) {
            if (GEngine) mixDevice = GEngine->GetMainAudioDevice();
            if (!FParse::Param(args, TEXT("NonRealtimeAudio")) || count > DriveMix::seconds * fps ||
                !mixDevice || !mixDevice->IsNonRealtime() || mixDevice->GetSampleRate() <= 0) {
                UE_LOG(LogTemp, Error, TEXT("NightMix requires -NonRealtimeAudio and a drive of at most 30 seconds"));
                return false;
            }
            auto* device = static_cast<::Audio::FMixerDevice*>(mixDevice.GetAudioDevice());
            auto* platform = device->GetAudioMixerPlatform();
            if (!platform || !platform->IsNonRealtime()) return false;
            mixRenderer = static_cast<::Audio::FMixerPlatformNonRealtime*>(platform);
            capture = true;
        }
#endif
        if (capture && !IFileManager::Get().MakeDirectory(*directory, true)) return false;

        game.hud = hud != 0;
        int32 finish=0;
        if (!number(TEXT("-NightFinish="),finish) || finish<0 || finish>=FinishCount) return false;
        game.finishes[int(model)] = finish;
        game.ownModel = model;
        game.setVehicle(model, spawn);
        // Start an aerial shot in free flight using a course's actual launch trim.
        if (FParse::Value(args,TEXT("-NightPlane="),list,false)) {
            TArray<FString> fields;
            int32 slot=0,course=0;
            if (list.ParseIntoArray(fields,TEXT(","),false)!=2 ||
                !FDefaultValueHelper::ParseInt(fields[0],slot) || slot<0 || slot>=Game::craftCount(Mode::Plane) ||
                !FDefaultValueHelper::ParseInt(fields[1],course) || course<0 || finish>=LiveryCount) return false;
            game.parkPlane(skyport::planeAt(slot),finish);
            if (course>=int32(game.craftCourses().size())) return false;
            game.positionCraft(course,0,true);
            game.pilot.startPad=-1;
        }
        // At the helm: hull, and where it lies and heads in metres and degrees.
        else if (FParse::Value(args,TEXT("-NightBoat="),list,false)) {
            TArray<FString> fields;
            float v[4]{};
            if (list.ParseIntoArray(fields,TEXT(","),false) != 4) return false;
            for (int32 i = 0; i < 4; ++i) if (!FDefaultValueHelper::ParseFloat(fields[i],v[i])) return false;
            if (v[0] < 0 || v[0] >= BoatCount || !waterAt({v[1],v[2]}) || finish>=LiveryCount) return false;
            game.launchBoat(Vessel(int(v[0])),finish);
            Boat& boat = game.skipper.boat;
            boat.p = {v[1],v[2],game.sea.at({v[1],v[2]}).z};
            boat.yaw = radians(v[3]);
            game.skipper.clear.fill({boat.p,boat.yaw});
            game.cutToCraft();
        }
        if (name==TEXT("race") && (!inputs.IsEmpty() || leadIn > 0)) {
            game.action(Action::EnterRace);
            game.action(Action::Confirm);
        }
        FString code;
        if (FParse::Value(args,TEXT("-NightRoom="),code)) {
            if (code==TEXT("Host")) game.hostRoom();
            else if (!game.joinRoom(TCHAR_TO_UTF8(*code))) return false;
        }
        const Vehicle& v = game.player;
        UE_LOG(LogTemp, Display, TEXT("NightDrive %s car=%d road=%d xyz=(%.2f,%.2f,%.2f)m yaw=%.1fdeg frames=%d %s fps=%d warmup=%d dir=%s"),
            *name, int32(v.model)+1, v.road, v.p.x, v.p.y, v.p.z, degrees(v.yaw), count, *timeStatus(game), fps, warmup, *directory);
        return true;
    }

    void frame(Game& game, float& delta, Controls& controls, uint64 inputStart) override {
        // A room's clock is real time.
        const float step = game.room.phase==Room::Alone ? 1.f / fps : delta;
        delta = 0;
        controls = {};
        if (game.requestQuit) return;
        if (warmup > 0) {
            --warmup;
            return;
        }
        if (leadIn > 0) {
            delta = 1.f / fps;
            const auto lead = [&] { return tour.line.empty() ? drive(game, laneIndex, pace) : followTour(game); };
            // Draw a tenth of a long approach, and all of its last two seconds.
            for (int32 i = 1; i < 10 && leadIn > 2*fps; ++i, --leadIn) game.frame(delta, lead());
            --leadIn;
            controls = lead();
            return;
        }
        const double now = FPlatformTime::Seconds();
        if (!pending.IsEmpty()) {
            if (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*pending) <= 0) {
                if (now - requested > 30) {
                    UE_LOG(LogTemp, Error, TEXT("NightDrive screenshot timed out %s"), *pending);
                    game.requestQuit = true;
                }
                return;
            }
            pending.Reset();
        }
#if UE_BUILD_DEVELOPMENT && UE_GAME
        if (!index && mixRenderer) {
            mixRenderer->SetRenderOnRequestOnly(true);
            mix = MakeShared<DriveMix, ESPMode::ThreadSafe>(int32(mixDevice->GetSampleRate()));
            mixDevice->RegisterSubmixBufferListener(mix.ToSharedRef(), mixDevice->GetMainSubmixObject());
        } else if (mix) {
            // The mixer's automatic step is fixed at device startup. Render the
            // previous frame at the drive's rate, skipping screenshot waits.
            FAudioCommandFence fence;
            fence.BeginFence();
            fence.Wait();
            mixRenderer->RenderAudio(1.0 / fps);
        }
#endif
        if (!tour.line.empty() && index < count) controls = followTour(game);
        sample(game,now);
        if (index < count && index % (3*fps) == 0 && index/(3*fps) < tripods.Num()) {
            // Park the car ahead of the lens, where the street lights are ranked. One that is being driven comes by itself.
            const Lens& eye = tripods[index/(3*fps)];
            const V2 ahead = eye.p.xy() + dir(eye.yaw)*24.f;
            Spawn stand{{ahead,game.city->landHeight(ahead)},eye.yaw,-1};
            for (const Garage& garage : Garages) if (garage.depth(eye.p.xy()) > 0) stand = garage.pad;
            if (inputs.IsEmpty()) game.setVehicle(game.player.model,stand);
            game.tripod = eye;
        }
        if (index == count || (index > 0 && index % fps == 0)) {
            const Vehicle& v = game.player;
            const auto& weather = game.weather;
            const FString paceStatus = pace ? FString::Printf(TEXT(" pace=%dkm/h"), pace) : FString();
            UE_LOG(LogTemp, Display, TEXT("NightDrive completed=%d/%d sim=%.3fs wall=%.3fs car=%d xyz=(%.2f,%.2f,%.2f)m speed=%.2fkm/h gear=%d %s weather=%s weatherFixed=%d cloud=%.3f rain=%.3f wet=%.3f phase=%.3fs%s"),
                index, count, game.seconds, now-started, int32(v.model)+1, v.p.x, v.p.y, v.p.z, v.kmh(), v.gear, *timeStatus(game),
                weatherTokens[weather.preset()], int32(weather.fixed), weather.cloud, weather.rain, weather.wet, weather.phase, *paceStatus);
            const Room& room = game.room;
            if (room.phase != Room::Alone) {
                UE_LOG(LogTemp, Display, TEXT("NightRoom phase=%d code=%s self=%d members=%d direct=%d clock=%.3f event=%d mode=%d elapsed=%.3f place=%d"),
                    int32(room.phase), *FString::ConstructFromPtrSize(room.code.data(), room.coded() ? Room::CodeLength : 0), room.self,
                    room.members, room.direct, room.clock, int32(game.race.event), int32(game.race.mode), game.race.elapsed, game.race.place);
                for (int slot = 0; slot < game.race.company; ++slot) {
                    const auto& rival = game.race.rivals[slot];
                    if (rival.person()) UE_LOG(LogTemp, Display, TEXT("NightRoom friend=%d ping=%d xyz=(%.2f,%.2f,%.2f)m speed=%.2fkm/h progress=%.1f"),
                        room.seat(slot), int32(room.ping[room.seat(slot)]), rival.car.p.x, rival.car.p.y, rival.car.p.z, rival.car.kmh(), rival.progress.distance);
                }
            }
        }
        if (index == count) {
#if UE_BUILD_DEVELOPMENT && UE_GAME
            finishMix();
#endif
            game.requestQuit = true;
            return;
        }
        delta = step;
        if (const V2* point = cursor.Find(index)) game.pointer = *point;
        if (index < inputs.Num()) controls = inputs[index];
        else if (!keys.IsEmpty()) dispatchKeys(game, inputStart);
        else if (tour.line.empty()) {
            if (index == 0) {
                if (name == TEXT("garage")) game.action(Action::Garage);
                if (name == TEXT("atlas")) game.action(Action::Atlas);
                if (name == TEXT("pause")) game.action(Action::Pause);
                if (name == TEXT("route")) game.action(Action::Routes);
                if (name == TEXT("race")) game.action(Action::EnterRace);
            }
            if (name == TEXT("garage") && index > 0 && index % fps == 0 && index < ModelCount*fps)
                game.action(Action::Next);
            if (name == TEXT("garage") && index == ModelCount*fps) game.action(Action::Confirm);
            if (name == TEXT("route") && index == fps) game.action(Action::Next);
            if (name == TEXT("route") && index == 2*fps) game.action(Action::Confirm);
            if (tripods.IsEmpty() && !game.paused()) controls = drive(game, laneIndex, pace);
        }
        if (movie || shots.Contains(index)) {
            pending = directory / FString::Printf(TEXT("%06d.%s"), index, bitmap ? TEXT("bmp") : TEXT("png"));
            requested = now;
            FScreenshotRequest::RequestScreenshot(pending, false, false, false, FIntRect(0,0,0,0), true);
        }
        ++index;
    }
};

} // namespace

TUniquePtr<Playback> createPlayback(Game& game) {
    FString scenario;
    if (!FParse::Value(FCommandLine::Get(), TEXT("-NightDrive="), scenario)) return nullptr;
    auto playback = MakeUnique<DrivePlayback>();
    if (!playback->configure(game, scenario)) {
        UE_LOG(LogTemp, Error, TEXT("Invalid NightDrive options or inaccessible files for %s"), *scenario);
        game.requestQuit = true;
    }
    return playback;
}

} // namespace night::host
#endif

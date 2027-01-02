#include "Host/NightspanGameMode.h"
#include "Host/NSPlayback.h"
#include "Host/NSPhone.h"
#include "Host/NSRoomBridge.h"
#include "Host/NSJoystick.h"
#include "Host/NSSpotify.h"
#include "Host/NSAppIcons.h"
#include "Async/Async.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GenericPlatform/GenericApplication.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformTime.h"
#include "Http.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/EngineVersion.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace {
using namespace night;

Quality graphicsPreset() {
    const TCHAR* args = FCommandLine::Get();
    if (FParse::Param(args, TEXT("NightCore"))) return Quality::Core;
    if (FParse::Param(args, TEXT("NightHigh"))) return Quality::High;
    bool high = FPlatformMemory::GetConstants().TotalPhysical >= 24ull * 1024 * 1024 * 1024;
    if (GConfig) GConfig->GetBool(TEXT("Nightspan"), TEXT("High"), high, GGameUserSettingsIni);
    return high ? Quality::High : Quality::Core;
}

FString paintKey(int index) {
    return FString::Printf(TEXT("Finish%d"), index + 1);
}

// By name, so that the menus may grow and change their order.
FString craftName(Mode craft, int index) {
    const auto name = Game::listing(craft,index).name;
    return FString::ConstructFromPtrSize(name.data(),name.size());
}

FString craftKey(Mode craft, int index) { return TEXT("Livery ") + craftName(craft,index); }

const TCHAR* craftSetting(Mode craft) { return craft==Mode::Plane ? TEXT("Plane") : TEXT("Boat"); }

constexpr int32 HandlingScale = 5;

FString keySetting(int device, int row) {
    return (device == Keys::Gamepad ? TEXT("Button") : TEXT("Key")) + FString(UTF8_TO_TCHAR(std::string(Keys::rows()[row].setting).c_str()));
}

void loadPreferences(Game& game) {
#if PLATFORM_MAC && !WITH_EDITOR
    if (FString icon; GConfig->GetString(TEXT("Nightspan"), TEXT("AppIcon"), icon, GGameUserSettingsIni)) {
        for (const int number : AppIconNumbers)
            if (icon==FString::FromInt(number)) game.appIcon=number;
    }
#endif
    int32 version=0;
    GConfig->GetInt(TEXT("Nightspan"), TEXT("HandlingScale"), version, GGameUserSettingsIni);
    for (int i=0; i<Handling::Count; ++i) {
        FString raw;
        if (!GConfig->GetString(TEXT("Nightspan"), UTF8_TO_TCHAR(Handling::ranges[i].key.data()),
                                raw, GGameUserSettingsIni) || raw.Len()>3) continue;
        const int value = FCString::Atoi(*raw);
        if (value<0 || raw!=FString::FromInt(value)) continue;
        // Older scales put 100 on a milder car, so their driving sliders start over at the tuned one.
        if ((version==HandlingScale || i>Handling::SteeringRow) && value<=Handling::Max && value%Handling::Step==0)
            game.handling.at(i)=value;
    }
    int32 traffic=0;
    if (GConfig->GetInt(TEXT("Nightspan"), TEXT("Traffic"), traffic, GGameUserSettingsIni) &&
        traffic>=0 && traffic<int(Game::densities.size()))
        game.setTraffic(Game::Density(traffic));
    int convergence=game.convergence;
    if (GConfig->GetInt(TEXT("Nightspan"),TEXT("GunConvergence"),convergence,GGameUserSettingsIni))
        game.convergence=std::clamp(convergence,50,int(Gun::Range))/50*50;
    GConfig->GetBool(TEXT("Nightspan"), TEXT("FriendArrows"), game.friendArrows, GGameUserSettingsIni);
    GConfig->GetBool(TEXT("Nightspan"), TEXT("Barricades"), game.race.barricades, GGameUserSettingsIni);
    game.music.met = GConfig->GetBool(TEXT("Nightspan"), TEXT("MusicBar"), game.music.shown, GGameUserSettingsIni);
    GConfig->GetBool(TEXT("Nightspan"), TEXT("MusicStarted"), game.music.started, GGameUserSettingsIni);
    int32 cars=100;
    if (GConfig->GetInt(TEXT("Nightspan"), TEXT("CarSound"), cars, GGameUserSettingsIni) && cars>=0 && cars<=100)
        game.music.cars=cars/100.f;
    int32 vibration=0;
    if (GConfig->GetInt(TEXT("Nightspan"), TEXT("Vibration"), vibration, GGameUserSettingsIni) &&
        vibration>=0 && vibration<=Game::Vibration::Most && vibration%Game::Vibration::Step==0)
        game.vibration.strength=vibration;
    if (FString name; GConfig->GetString(TEXT("Nightspan"), TEXT("Name"), name, GGameUserSettingsIni))
        game.room.mine = Room::legible(TCHAR_TO_UTF8(*name));
    int32 vehicle=0;
    if (GConfig->GetInt(TEXT("Nightspan"), TEXT("Vehicle"), vehicle, GGameUserSettingsIni) &&
        vehicle>=0 && vehicle<ModelCount) {
        game.ownModel=Model(vehicle);
        game.setVehicle(game.ownModel,game.city->garage);
    }
    for (const auto device : {Keys::Keyboard, Keys::Gamepad}) {
        std::array<std::string, Keys::Count> names;
        std::array<std::string_view, Keys::Count> saved;
        for (int i=0; i<Keys::Count; ++i) {
            if (FString name; GConfig->GetString(TEXT("Nightspan"), *keySetting(device,i), name, GGameUserSettingsIni))
                names[i] = TCHAR_TO_UTF8(*name);
            saved[i] = names[i];
        }
        game.keys.load(device, saved);
    }
}

// The keys as Unreal knows them.
struct KeyMap {
    struct Bound { Action action; FKey key; int places; };
    static FKey unrealKey(std::string_view name) {
        return FKey(FName(FString::ConstructFromPtrSize(name.data(), name.size())));
    }
    TArray<Bound> all;
    TArray<Bound,TInlineAllocator<4>> carried; // Remapped pedals already down when a jump changed their keys.
    bool carrying(const FKey& key) const {
        return carried.ContainsByPredicate([&](const Bound& bound) {return bound.key==key;});
    }
    FKey fireKey = unrealKey(Keys::FireKey), fireButton = unrealKey(Keys::FireButton);
    FKey gas, brake; // On the gamepad.
    Keys from;
    KeyMap() { read(from); }
    void read(const Keys& keys) {
        from = keys;
        all.Reset();
        for (const auto& bound : keys.bound()) {
            const FKey key = unrealKey(bound.key);
            all.Add({bound.action, key, bound.places});
            // Both sides of the keyboard have one of these.
            if (key == EKeys::LeftShift) all.Add({bound.action, EKeys::RightShift, bound.places});
            if (key == EKeys::LeftAlt) all.Add({bound.action, EKeys::RightAlt, bound.places});
            if (bound.device == Keys::Gamepad && (bound.places&Keys::Road)) {
                if (bound.action == Action::Prev) gas = key;
                if (bound.action == Action::Next) brake = key;
            }
        }
    }
    bool any(Action action, int place, TFunctionRef<bool(const FKey&)> test) const {
        for (const auto& bound : all) if (bound.action == action && (bound.places&place) && test(bound.key)) return true;
        return false;
    }
    bool has(const FKey& key, int place) const {
        return all.ContainsByPredicate([&](const Bound& bound) { return bound.key == key && (bound.places&place); });
    }
    bool steers(const FKey& key, int place) const {
        return all.ContainsByPredicate([&](const Bound& bound) { return bound.key == key && (bound.places&place) && turns(bound.action); });
    }
    // E raises and X lowers the bow of a boat, unless the player gave the key to something that works there.
    bool trims(const FKey& key) const {
        return (key == EKeys::X || key == EKeys::E) && !all.ContainsByPredicate([&](const Bound& bound) {
            return bound.key == key && (bound.places&Keys::Road);
        });
    }
    // Keyboard music shortcuts leave the driver's controller hints in place.
    bool plays(const FKey& key, int place) const {
        return all.ContainsByPredicate([&](const Bound& bound) { return bound.key == key && (bound.places&place) && Music::owns(bound.action); });
    }
    static bool turns(Action action) {
        return action == Action::Prev || action == Action::Next || action == Action::Left || action == Action::Right;
    }
    static bool held(Action action) {
        return turns(action) || action == Action::Handbrake || action == Action::Nitro || action == Action::LookBack || action == Action::Reset;
    }
};

float stick(float amount, float dead, float full = 1) {
    return std::copysign(sat((std::abs(amount) - dead) / (full - dead)), amount);
}

// The first half of a trigger is the first half of the push, which the engine and the brakes give much earlier.
float trigger(float pulled) { return std::pow(stick(std::max(0.f, pulled), .03f, .96f), 1.35f); }

float rawAxis(const APlayerController& pc, const FKey& key) {
    // The engine's default stick dead zone and mouse scaling precede GetKeyValue.
    // Do the filtering once here in display-independent units.
    return pc.PlayerInput ? pc.PlayerInput->GetRawKeyValue(key) : 0.f;
}

bool axisHeld(const APlayerController& pc, const FKey& key) {
    const float dead = key==EKeys::Gamepad_LeftX ? .08f : key==EKeys::Gamepad_LeftY ? .085f : .02f;
    return std::abs(rawAxis(pc,key)) > dead;
}

// A trigger is bound by button name but drives a pedal through its analog axis.
const FKey& pedalInput(const FKey& key) {
    if (key==EKeys::Gamepad_RightTrigger) return EKeys::Gamepad_RightTriggerAxis;
    if (key==EKeys::Gamepad_LeftTrigger) return EKeys::Gamepad_LeftTriggerAxis;
    return key;
}

bool pedalHeld(const APlayerController& pc, const FKey& key) {
    const FKey& source=pedalInput(key);
    return source==key ? pc.IsInputKeyDown(key) : axisHeld(pc,source);
}

bool gameWindowActive(const UGameViewportClient* client) {
    const auto window = FSlateApplication::Get().GetActiveTopLevelWindow();
    return window && client && client->GetWindow() == window;
}

bool keyboardShortcut(const APlayerController& pc) {
    // Mac maps Command to Control for some input paths. Include a complete
    // modifier tap within one frame, even if it has already been released.
    for (const auto& key : {EKeys::LeftCommand, EKeys::RightCommand, EKeys::LeftControl, EKeys::RightControl})
        if (pc.IsInputKeyDown(key) || pc.WasInputKeyJustPressed(key) || pc.WasInputKeyJustReleased(key)) return true;
    return false;
}

Controls readControls(APlayerController& pc, V2 look, const Game& game, const KeyMap& map, TConstArrayView<FKey> menuKeys,
                      TConstArrayView<FInputKeyEventArgs> later = {}, TConstArrayView<FKey> taps = {}) {
    const Screen screen = game.screen;
    const bool shortcut = keyboardShortcut(pc);
    const bool jumping=game.jumping() && screen==Screen::Drive;
    const auto physical = [&](const FKey& key) {
        if (shortcut && !key.IsGamepadKey()) return false;
        if ((!game.paused() || screen==Screen::Photo) && menuKeys.Contains(key)) return false;
        // Before the first transition still due this frame, the key was in the opposite state.
        for (const auto& event : later)
            if (event.Key == key) return event.Event == IE_Released;
        return pc.IsInputKeyDown(key) || taps.Contains(key);
    };
    const auto held = [&](const FKey& key) {return (!jumping || !map.carrying(key)) && physical(key);};
    const int place = screen==Screen::Photo ? Keys::Photo : Keys::Road;
    const auto down = [&](Action action) { return map.any(action, place, held); };
    auto axis = [&](const FKey& key) {
        return (!game.paused() || screen==Screen::Photo) && menuKeys.Contains(key) ? 0.f : rawAxis(pc, key);
    };
    Controls input;
    // A thumb never rests right in the middle and never pushes quite level.
    const float steer = stick(axis(EKeys::Gamepad_LeftX), .08f, .92f);
    const bool inspecting = screen == Screen::Garage || game.setup();
    // The triggers know how far they are pressed. Any other button is all or nothing.
    const bool rotor = game.pilot.active && screen == Screen::Drive && skyport::rotorcraft(game.pilot.plane.craft);
    const auto lever = [&](float value) {
        return rotor ? stick(std::max(0.f,value),.03f,.96f) : trigger(value);
    };
    const auto pedal = [&](const FKey& bound, const FKey& standard) {
        const FKey& key = inspecting || screen==Screen::Photo ? standard : bound;
        const FKey& source=pedalInput(key);
        return source==key ? float(physical(key)) : lever(axis(source));
    };
    float power = jumping && map.carrying(map.gas) ? 0.f : pedal(map.gas, EKeys::Gamepad_RightTrigger);
    float brake = jumping && map.carrying(map.brake) ? 0.f : pedal(map.brake, EKeys::Gamepad_LeftTrigger);
    if (jumping) for (const auto& bound : map.carried) {
        float& amount=bound.action==Action::Prev ? power : brake;
        amount=std::max(amount,pedal(bound.key,bound.key));
    }
    input.lookX = look.x;
    input.lookY = look.y;
    if (inspecting) {
        // W and S browse cars. Only the triggers should move the camera.
        input.throttle = power;
        input.brake = brake;
        input.analog = game.gamepad || power > 0 || brake > 0 || len2(look) > 0;
        return input;
    }
    const bool flying=game.pilot.active && screen==Screen::Drive;
    const auto typed = [&](Action action) { // Of the pedals only the keys, since the triggers are read above.
        return map.any(action, place, [&](const FKey& key) {
            // Of the arrow aliases, only Down brakes a jet.
            if (flying && (key==EKeys::Up || key==EKeys::Left || key==EKeys::Right)) return false;
            return !key.IsGamepadKey() && held(key);
        });
    };
    const bool left = flying ? typed(Action::Left) : down(Action::Left);
    const bool rightward = flying ? typed(Action::Right) : down(Action::Right);
    input.steer = left || rightward ? float(rightward) - float(left) : steer;
    const bool forward = typed(Action::Prev), backward = typed(Action::Next);
    input.brake = backward ? 1.f : brake;
    input.lookBack = map.any(Action::LookBack, Keys::Road, held);
    input.reset = map.any(Action::Reset, Keys::Road, held);
    // W pulls up in a plane or on a jump. A held pedal stays a pedal over the lip.
    // W drives a rotorcraft forward, with the same physical stick direction.
    const bool pull=jumping ? forward && !game.heldGas : flying && typed(rotor ? Action::Handbrake : Action::Nitro);
    const bool push=jumping ? backward && !game.heldBrake : flying && typed(rotor ? Action::Nitro : Action::Handbrake);
    const float pitch=flying || jumping ? -stick(axis(EKeys::Gamepad_LeftY),.085f,.96f) : 0.f;
    if (flying || jumping) {
        input.pitch=pull || push ? float(pull)-float(push) : pitch;
        input.rudder=float(held(EKeys::E) || held(EKeys::Gamepad_RightShoulder))-
                     float(held(EKeys::Q) || held(EKeys::Gamepad_LeftShoulder));
    }
    if (flying) {
        input.nitro=held(EKeys::V) || held(EKeys::Gamepad_FaceButton_Bottom); // The afterburner.
        input.fire=held(map.fireKey) || held(map.fireButton);
        if (rotor) {
            input.throttle=forward ? 1.f : power;
            input.nitro=input.nitro && skyport::drone(game.pilot.plane.craft);
        } else if (game.pilot.taxiing()) {
            // On the ground a plane drives like a car, until Space or the button calls for takeoff power.
            input.takeoff=forward || input.nitro;
            input.pitch=pull || push ? 0.f : pitch;
            input.throttle=pull ? 1.f : power;
            if (backward && game.pilot.plane.speed<.5f) input.brake=0; // Only S goes on to back up.
            if (push) input.brake=1;
        } else {
            input.takeoff=input.nitro && game.pilot.grounded;
            if (input.brake==0) input.throttle=forward ? 1.f : power;
        }
        input.analog=input.pad=game.gamepad || steer!=0 || pitch!=0 || power>0 || brake>0;
        return input;
    }
    // Holding the brake at a stop turns to reverse with every kind of pedal. A trigger that only rests under a finger does not.
    input.directional = brake > .15f || game.player.gear < 0 || ((forward || backward) && brake == 0.f);
    // Keep the two pedals independent until the road filter sees both.
    input.throttle = forward ? 1.f : power;
    // A resting trigger must not switch the keyboard to instantaneous steering.
    input.analog = input.pad = !left && !rightward && (game.gamepad || steer != 0 || power > 0 || brake > 0);
    input.pressed = held(EKeys::Gamepad_LeftThumbstick);
    input.handbrake = !jumping && map.any(Action::Handbrake, Keys::Road, held);
    input.nitro = map.any(Action::Nitro, Keys::Road, held);
    if (game.skipper.active && screen==Screen::Drive) {
        const auto trim = [&](const FKey& key) { return map.trims(key) && held(key); };
        const bool raise = trim(EKeys::E), lower = trim(EKeys::X);
        // Back raises the bow of a boat that has left the water, as in a plane.
        input.pitch = raise || lower ? float(raise)-float(lower) : -stick(axis(EKeys::Gamepad_LeftY), .2f, .96f);
    }
    return input;
}

// Menu movement walks the visible rows. Showroom playback visits the entire catalog in model order.
void menuStep(Game& game,Action action) {
    if (game.screen==Screen::Garage && (action==Action::Next || action==Action::Prev)) game.filterGarage(action);
    else game.action(action);
}

bool joinOffered(const Canvas& seen) {
    return std::ranges::any_of(seen.buttons, [](const Canvas::Button& button) {
        return button.action==Action::JoinEvent && !button.off;
    });
}

void buttons(APlayerController& pc, Game& game, const KeyMap& map, const Canvas& seen, TArray<FKey, TInlineAllocator<8>>& menuKeys) {
    const bool shortcut = keyboardShortcut(pc);
    auto tapped = [&](const FKey& key) { return (!shortcut || key.IsGamepadKey()) && pc.WasInputKeyJustPressed(key); };
    const int place = game.place();
    const auto pressed = [&](Action action) { return map.any(action, place, tapped); };
    const auto press = [&](Action action) {
        if (!pressed(action)) return false;
        menuStep(game,action);
        return true;
    };
    const bool flying=game.screen==Screen::Drive && game.pilot.active;
    if ((!flying && pressed(Action::Back)) || pressed(Action::Pause)) {
        game.action(Action::Back);
        return;
    }
    if (game.screen==Screen::Room) {
        if (shortcut && pc.WasInputKeyJustPressed(EKeys::C)) game.action(Action::CopyCode);
        if (shortcut && pc.WasInputKeyJustPressed(EKeys::V)) game.action(Action::PasteCode);
        if (game.nameEntry) {
            // The letters come with typed(). Their keys must not be shortcuts as well.
            if (tapped(EKeys::Enter) || tapped(EKeys::Gamepad_FaceButton_Bottom)) game.action(Action::Confirm);
            else if (tapped(EKeys::Up) || tapped(EKeys::Gamepad_DPad_Up)) game.action(Action::Prev);
            else if (tapped(EKeys::Down) || tapped(EKeys::Gamepad_DPad_Down)) game.action(Action::Next);
            else if (tapped(EKeys::Gamepad_DPad_Left)) game.action(Action::Left);
            else if (tapped(EKeys::Gamepad_DPad_Right)) game.action(Action::Right);
            return;
        }
        if (game.codeEntry) {
            // Every key belongs to the code, so none of the shortcuts below apply.
            const FKey numbers[] = {EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,
                                    EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
            for (const char c : Room::Alphabet)
                if (tapped(c<='9' ? numbers[c-'1'] : FKey(FName(FString::Chr(c))))) game.typeCode({&c,1});
            if (tapped(EKeys::BackSpace) || tapped(EKeys::Gamepad_FaceButton_Left)) game.action(Action::EraseCode);
            if (tapped(EKeys::Enter)) game.action(Action::JoinRoom);
            else if (tapped(EKeys::SpaceBar) || tapped(EKeys::Gamepad_FaceButton_Bottom)) game.action(Action::Confirm);
            else if (tapped(EKeys::Up) || tapped(EKeys::Gamepad_DPad_Up)) game.action(Action::Prev);
            else if (tapped(EKeys::Down) || tapped(EKeys::Gamepad_DPad_Down)) game.action(Action::Next);
            else if (tapped(EKeys::Left) || tapped(EKeys::Gamepad_DPad_Left)) game.action(Action::Left);
            else if (tapped(EKeys::Right) || tapped(EKeys::Gamepad_DPad_Right)) game.action(Action::Right);
            return;
        }
    }
    const bool road = game.mode()==Mode::Road;
    if (game.screen==Screen::Drive && road && tapped(EKeys::Gamepad_FaceButton_Bottom) &&
        seen.screen==Screen::Drive && joinOffered(seen)) {
        // An expired offer must not fall through to a nearby garage, race or a menu-only invitation.
        const auto call = game.invitation();
        if (call && !call->joined && (!call->running || call->wait>0)) game.action(Action::JoinEvent);
        return;
    }
    if (pressed(Action::JoinEvent)) {
        // Only a visible invitation takes Enter away from the focused menu action.
        if (!game.paused() || game.joining() || joinOffered(seen)) game.action(Action::JoinEvent);
        else if (!game.inMap() && tapped(EKeys::Enter)) game.action(Action::Confirm);
        return;
    }
    if (press(Action::PlayTogether) || press(Action::PairPhone)) return;
    if (game.screen==Screen::Drive && !game.race.active && (press(Action::EnterChase) || press(Action::EnterRace))) return;
    if (game.race.active && press(Action::RestartRace)) return;
    if (game.screen==Screen::Drive && map.any(Action::Confirm, Keys::Menu, tapped)) {
        const bool skip = game.race.finished() || (road && game.race.intro());
        const bool racePad = game.nearbyRace()>=0;
        const bool garagePad = road && game.nearbyGarage()>=0; // For planes and boats see tapGarage.
        if (skip || racePad || garagePad) {
            // Consume Select through release so the same press cannot drive the vehicle.
            for (const auto& bound : map.all)
                if (bound.action==Action::Confirm && (bound.places&Keys::Menu) && tapped(bound.key)) menuKeys.AddUnique(bound.key);
            game.action(skip ? Action::Confirm : racePad ? Action::EnterRace : Action::Garage);
            return;
        }
    }
    if (press(Action::Time)) return;
    if (game.screen == Screen::Time && press(Action::Weather)) return;
    for (const auto action : {Action::Garage, Action::Atlas, Action::Routes, Action::Hud, Action::Photo, Action::FriendArrows, Action::QualitySwitch})
        press(action);
    for (int i = 0; i < GarageShortcuts; ++i) {
        const auto pick = Action(int(Action::Pick1) + i);
        if (!pressed(pick)) continue;
        if (game.inMap() && i<int(destinations().size())) game.select(i);
        else game.action(pick);
    }
    if (game.screen == Screen::Garage &&
        (press(Action::Cars) || press(Action::Bikes) || press(Action::Craft) || press(Action::Drones) || press(Action::Helicopters) || press(Action::NextType) ||
         press(Action::PrevClass) || press(Action::NextClass))) return;
    press(Action::Repair);
    if (game.paused()) {
        if (game.onList()) {
            press(Action::Prev);
            press(Action::Next);
        }
        if (!game.inMap()) {
            press(Action::Left);
            press(Action::Right);
        }
        press(Action::Confirm);
    } else press(Action::Camera);
}

std::shared_ptr<City> layOutCity() { return std::make_shared<City>(makeCity()); }

TFuture<std::shared_ptr<City>> earlyCity;
#if !WITH_EDITOR
// The layout takes over a second, so the game starts it while the engine is still opening.
FDelayedAutoRegisterHelper earlyStart(EDelayedRegisterRunPhase::TaskGraphSystemReady, [] {
    earlyCity = Async(EAsyncExecution::Thread, [] {
        // Such a thread has no memory cache of its own, and without one it takes half as long again.
        FMemory::SetupTLSCachesOnCurrentThread();
        auto city = layOutCity();
        FMemory::ClearAndDisableTLSCachesOnCurrentThread();
        return city;
    });
});
#endif
} // namespace

struct FNightspanRuntime {
    night::Game game{earlyCity.IsValid() ? earlyCity.Consume() : layOutCity(), graphicsPreset()};
    TUniquePtr<night::host::Scene> scene;
    TUniquePtr<night::host::Lighting> lighting;
    TUniquePtr<night::host::Audio> audio;
    TSharedPtr<ISceneViewExtension> upscaler = night::host::createUpscaler();
    night::host::PhoneController phone;
    night::host::TransmitterReader transmitter;
    night::host::SpotifyPlayer spotify;
    night::host::AppIcons appIcons;
    std::array<FDynamicForceFeedbackHandle,4> motorHandles{};
    float vibrating = 0; // Seconds without a break.
    night::host::RoomBridge room;
#if !UE_BUILD_SHIPPING
    TUniquePtr<night::host::Playback> playback = night::host::createPlayback(game);
#endif
    FIntPoint viewport = FIntPoint::ZeroValue;
    night::Quality appliedQuality = game.quality;
    bool neutral = false, pad = false, started = false, heldLook = false;
    float loading = 0; // Seconds behind the loading screen.
    night::V2 pendingMouse{}, pressedAt{}, lastPointer{};
    TOptional<night::V2> pointerStart, pointerEnd;
    bool pointerDown = false, dragging = false, rightDrag = false;
    std::optional<std::pair<night::Action,int>> pressedFriend;
    bool tuningChanged = false;
    bool carsChanged = false; // How loud they are, saved once the slider rests.
    bool updateNotice = false;
    std::optional<night::Action> stickMove; // Where the left stick is held in a menu, and when it moves on.
    float stickWait = 0;
    bool stickRested = false; // It has come back since driving.
    bool enteringMap = false, pinDrag = false;
    double lastClick = 0; // On the map. A second one right after it teleports there.
    night::V2 clickedAt{};
    float pinHeld = 0; // Seconds the keys have been moving the pin.
    night::V2 idlePointer{-2,-2}; // Where the mouse rested when the keys took over.
    uint64 inputStart = 0;
    TArray<FInputKeyEventArgs, TInlineAllocator<12>> transitions;
    TArray<FKey, TInlineAllocator<4>> keyPresses;
    bool liveMac = false, windowFocused = false, discardPadInput = false;
    TWeakPtr<SWindow> inputWindow;
    TArray<FKey, TInlineAllocator<8>> menuKeys;
    KeyMap keyMap;
    FKey caught; // Pressed while an action waits for its new key.
    FKey padKey; // Select, pressed in a plane or boat at rest on its pad, and for how long.
    float padHeld = 0;
    FKey keyboardPress;
    bool padBeforeMenu = false;
    std::array<float,6> padAxes{};
    FString pendingPhoto, lastPhoto;
    night::Canvas overlay;

    void windowDeactivated() { discardPadInput = true; }

    void beforeDraw(UGameViewportClient* client) {
        // The viewport can first acquire its Retina size between BeginPlay and
        // the first tick. Budget the render targets before the view family exists.
        FVector2D pixels = FVector2D::ZeroVector;
        client->GetViewportSize(pixels);
        const FIntPoint size(int32(pixels.X), int32(pixels.Y));
        if (size.X <= 0 || size.Y <= 0) return;
        if (size != viewport || game.quality != appliedQuality) {
            night::host::applyQuality(game.quality, size);
            viewport = size;
            game.aspect = std::max(1.25f,float(size.X)/size.Y);
            appliedQuality = game.quality;
        }
        // Lay out the panels once so the postprocess mask and the HUD share exact pixel bounds.
        if (!pendingPhoto.IsEmpty() || (scene && !scene->ready())) overlay = {};
        else overlay = night::drawInterface(game, size.X, size.Y);
        if (lighting) lighting->backdrop(overlay);
    }

    bool menuInput(APlayerController& pc, float dt) {
        using namespace night;
        // The left stick moves through a menu like the D-pad. One still held from driving has to come back first.
        const V2 lean{rawAxis(pc,EKeys::Gamepad_LeftX),-rawAxis(pc,EKeys::Gamepad_LeftY)};
        std::optional<Action> tilted;
        if (len2(lean)>.5f*.5f) tilted = std::abs(lean.x)>std::abs(lean.y) ?
            (lean.x>0 ? Action::Right : Action::Left) : lean.y>0 ? Action::Next : Action::Prev;
        const bool again = tilted == std::exchange(stickMove, tilted);
        stickWait = game.paused() && game.screen != Screen::Photo ? stickWait-dt : 1e9f;
        stickRested = game.paused() && (stickRested || len2(lean)<.16f*.16f);
        if (!game.paused()) enteringMap = true; // The button that opens the map must not push the pin away.
        game.music.held.reset();
        game.music.hovered = false;
        if (!game.paused() || game.screen == Screen::Photo || overlay.width<=0 || overlay.height<=0)
            return false;
        game.music.hovered = overlay.overMusic;
        V2 pixel{game.pointer.x*overlay.width,game.pointer.y*overlay.height};
        if (!isAutomated()) {
            if (!pc.GetMousePosition(pixel.x,pixel.y)) pixel = {-1,-1};
            if (pointerEnd) pixel = *pointerEnd;
            if (pixel.x>=overlay.width || pixel.y>=overlay.height) pixel = {-1,-1};
            game.pointer = {pixel.x/overlay.width,pixel.y/overlay.height};
            if (len2(pixel-idlePointer)<4) game.pointer = {-1,-1};
            else idlePointer = {-2,-2};
        }
        const bool garage = game.screen == Screen::Garage || game.setup();
        const bool map = game.inMap() && overlay.mapScale>0;
        const bool onMap = map && overlay.overMap(pixel);
        const bool shortcut = keyboardShortcut(pc);
        const auto pressed = [&](const FKey& key) {return (!shortcut || key.IsGamepadKey()) && pc.WasInputKeyJustPressed(key);};
        const int place = game.place();
        const auto tapped = [&](Action action) {return keyMap.any(action,place,pressed);};
        const auto held = [&](Action action) {
            return keyMap.any(action,place,[&](const FKey& key) {return !shortcut && pc.IsInputKeyDown(key);});
        };
        if (tilted && !game.binding && (!again || stickWait<=0) &&
            (!game.inMap() || (map && game.onList() && stickRested))) {
            stickWait = again ? .13f : .38f;
            menuStep(game,*tilted);
            if (map) return true;
        }
        // Use the same pictured friend as a click. This map row has no destination to pin or clear.
        const bool quick = game.selection==QuickTPRow && (map || game.screen==Screen::Pause);
        if (quick && tapped(map ? Action::Teleport : Action::Confirm)) {
            for (const auto& row : overlay.buttons) if (row.index==QuickTPRow && !mapEvent(row.action)) {
                press(game,overlay,row);
                break;
            }
            return true;
        }
        const float scroll = rawAxis(pc,EKeys::MouseWheelAxis);
        const float wheel = scroll != 0 ? clamp(scroll,-2.f,2.f) :
            float(pressed(EKeys::MouseScrollUp))-float(pressed(EKeys::MouseScrollDown));
        if (garage && wheel != 0) {
            // A wheel over the list browses models. Everywhere else it frames the car.
            for (const auto& row : overlay.buttons) {
                if (row.action != Action::Select) continue;
                const auto d = pixel-row.p;
                if (d.x>=0 && d.x<row.size.x && d.y>=0 && d.y<row.size.y*1.14f) {
                    menuStep(game,wheel>0 ? Action::Prev : Action::Next);
                    return true;
                }
            }
            auto& rig = game.previewRig;
            rig.zoom = clamp(rig.zoom*std::exp2(.15f*wheel),.72f,1.60f);
            rig.lookTimer = -1;
        }
        if (map) {
            // Use the projection that was actually presented, including the
            // fitted route view, before taking over with a manual gesture.
            game.mapCenter = overlay.mapCenter;
            game.mapZoom = overlay.mapZoom;
            if (tapped(Action::Teleport)) {
                game.action(game.mapGoal() ? Action::Teleport : Action::ClearRoute);
                return true;
            }
            for (const auto action : {Action::ClearRoute, Action::Areas, Action::SetRoute, Action::Level, Action::MapGarage, Action::Pin, Action::Fit}) {
                if (!tapped(action)) continue;
                game.action(action);
                return true;
            }
            const float step = std::min(.06f,dt);
            const float analog = stick(rawAxis(pc,EKeys::Gamepad_RightTriggerAxis),.08f) -
                                 stick(rawAxis(pc,EKeys::Gamepad_LeftTriggerAxis),.08f);
            float zoom = (onMap ? .34f*wheel : 0.f) + 2.4f*step*analog;
            if (!game.gamepad) zoom += .63f*(float(tapped(Action::ZoomIn))-float(tapped(Action::ZoomOut)));
            if (zoom != 0) {
                const V2 anchor = onMap && wheel ? overlay.worldAt(pixel) :
                                  game.movingPin() ? game.mapCursor : overlay.mapCenter;
                game.zoomMap(std::exp2(zoom),anchor);
            }
            if (game.onList() && tapped(Action::Left)) {
                game.action(Action::Left);
                pinHeld=0;
                return true;
            }
            if (!held(Action::Right) && !held(Action::Left) && !held(Action::Prev) && !held(Action::Next)) enteringMap=false;
            V2 movement = !game.onList() && stickRested ? lean : V2{}, keys{};
            // A light push creeps along one street, a full one crosses the city.
            const float push = stick(len(movement),.16f);
            movement = unit(movement)*(push*lerp(.3f,.9f,push));
            if (!game.onList()) {
                // Wait for driving keys to be released when opening the map mid-turn.
                const auto direction = [&](Action way) {return float((held(way) && !enteringMap) || tapped(way));};
                keys = {direction(Action::Right)-direction(Action::Left),direction(Action::Next)-direction(Action::Prev)};
            }
            // The pin sets off at once. A tap still places it, and holding the key crosses the city.
            pinHeld = len2(keys)>0 ? pinHeld+step : 0;
            if (pinHeld>0) {
                movement += unit(keys)*lerp(.22f,.9f,smooth(.06f,.35f,pinHeld));
                idlePointer = pixel;
            }
            if (len2(movement)>.0000001f) {
                movePin(game,overlay,movement*step);
                if (game.onList()) return true;
            }
        }
        if (pixel.x<0 || pixel.y<0) {
            pointerDown = dragging = false;
            return false;
        }
        // A friend can leave or a row can move under a held mouse button.
        const auto friendChoice = [&](const Canvas::Button* b) -> std::optional<std::pair<Action,int>> {
            if (!b || b->off) return {};
            if (game.screen==Screen::QuickTP) return std::pair{b->action,b->index};
            if (game.screen!=Screen::Pause && !map) return {};
            if (b->index==QuickTPRow && !mapEvent(b->action)) return std::pair{b->action,b->index};
            if (quick && (b->action==Action::Confirm || b->action==Action::Teleport))
                return std::pair{b->action,int(game.teleportTargets())};
            return {};
        };
        if (!pointerDown && (pressed(EKeys::LeftMouseButton) || (garage && pressed(EKeys::RightMouseButton)))) {
            pointerDown = true;
            rightDrag = !pressed(EKeys::LeftMouseButton);
            dragging = false;
            pressedAt = lastPointer = pointerStart.Get(pixel);
            pressedFriend = friendChoice(overlay.buttonAt(pressedAt));
            pinDrag = map && game.movingPin() && !rightDrag && len2(pressedAt-overlay.pixelAt(game.mapCursor))<18*18;
        }
        if (!pointerDown) return false;
        const FKey& dragButton = rightDrag ? EKeys::RightMouseButton : EKeys::LeftMouseButton;
        if (const auto* track=overlay.buttonAt(pressedAt); track && !rightDrag) {
            if (Music::owns(track->action) && (Music::slides(track->action) || track->contains(pixel)) && pc.IsInputKeyDown(dragButton))
                game.music.held = track->action;
            if (Music::slides(track->action) || (game.screen==Screen::Handling && track->action==Action::Adjust)) {
                if (pixel.x>=0) {
                    const float inset=track->size.y*(6.f/28.f);
                    press(game,overlay,*track,sat((pixel.x-track->p.x-inset)/(track->size.x-2*inset)));
                }
                if (!pc.IsInputKeyDown(dragButton) || pc.WasInputKeyJustReleased(dragButton))
                    pointerDown = dragging = false;
                return true;
            }
        }
        const float tolerance = garage ? 3.f : std::max(3.f,overlay.height*.005f);
        if (len2(pixel-pressedAt)>tolerance*tolerance) dragging = true;
        if (dragging && garage && !overlay.buttonAt(pressedAt)) {
            // A drag is a displacement, independent of the frame interval.
            const V2 travel = pixel-lastPointer;
            auto& rig = game.previewRig;
            // Keep turning at the display edge even when the drag starts in
            // the middle. The pointer stays visible and can leave the window.
            float turn = travel.x*(Tau/overlay.width);
            if (travel.x == 0 && pc.IsInputKeyDown(dragButton)) {
                const float edge = smooth(12.f,2.f,overlay.width-1-pixel.x) - smooth(12.f,2.f,pixel.x);
                turn += edge*radians(105)*std::min(dt,.05f);
            }
            rig.orbit = wrapAngle(rig.orbit + turn);
            rig.tilt = clamp(rig.tilt + travel.y*(radians(65)/overlay.height),radians(4),radians(60));
            rig.lookTimer = -1;
            lastPointer = pixel;
        } else if (dragging && pinDrag) {
            if (onMap) game.pinAt(overlay.worldAt(pixel),-1,true);
        } else if (dragging && map && overlay.overMap(pressedAt)) {
            game.panMap(overlay.mapCenter+(lastPointer-pixel)/overlay.mapScale);
            lastPointer = pixel;
        }
        if (!pc.WasInputKeyJustReleased(dragButton)) {
            if (!pc.IsInputKeyDown(dragButton)) pointerDown = dragging = false;
            return false;
        }
        pointerDown = false;
        if (dragging || rightDrag) {
            dragging = false;
            return true;
        }
        const Canvas::Button* button = overlay.buttonAt(pixel);
        if (button != overlay.buttonAt(pressedAt) || pressedFriend!=friendChoice(button)) return true;
        if (onMap && (!button || mapEvent(button->action))) {
            const double now = FPlatformTime::Seconds();
            const bool twice = now-lastClick<.35 && len2(pixel-clickedAt)<8*8;
            lastClick = now;
            clickedAt = pixel;
            if (twice && game.mapGoal()) {
                game.action(Action::Teleport);
                return true;
            }
        }
        if (!button) {
            if (onMap) game.pinAt(overlay.worldAt(pixel));
        } else press(game,overlay,*button);
        return true;
    }

    // Unreal passes this on with every picture and stops it when the game ends.
    void vibrate(APlayerController& pc, bool driving, float dt) {
        const auto& sides = game.vibration.now;
        std::array<float,4> motors{sides[0].x, sides[0].y, sides[1].x, sides[1].y};
        vibrating = std::ranges::any_of(motors, [](float motor) { return motor > 0; }) ? vibrating + dt : 0.f;
        // On a Mac one vibration lasts for 30 s. After a picture without any, the next one starts afresh.
        if (!driving || vibrating > 25.f) {
            motors = {};
            vibrating = 0;
        }
        for (int i = 0; i < 4; ++i)
            motorHandles[i] = pc.PlayDynamicForceFeedback(motors[i], -1.f, i==0, i==1, i==2, i==3, EDynamicForceFeedbackAction::Start, motorHandles[i]);
    }

    void updateMenuKeys(APlayerController& pc, night::Screen before) {
        keyMap.carried.RemoveAll([&](const KeyMap::Bound& bound) {
            return !pedalHeld(pc,bound.key) || pc.WasInputKeyJustReleased(pedalInput(bound.key));
        });
        menuKeys.RemoveAll([&](const FKey& key) {
            return key.IsAxis1D() ? !axisHeld(pc,key) :
                !pc.IsInputKeyDown(key) || pc.WasInputKeyJustReleased(key);
        });
        if (keyboardShortcut(pc)) {
            // A shortcut's letter can outlast Command. Keep it consumed
            // through release, just like the buttons used to leave a menu.
            for (const auto& bound : keyMap.all)
                if (KeyMap::held(bound.action) && (bound.places&night::Keys::Road) && !bound.key.IsGamepadKey() && pc.IsInputKeyDown(bound.key))
                    menuKeys.AddUnique(bound.key);
            if (game.pilot.active || game.skipper.active || game.jumping())
                for (const FKey& key : {EKeys::Q,EKeys::E})
                    if (pc.IsInputKeyDown(key)) menuKeys.AddUnique(key);
        }
        if (before == night::Screen::Drive) {
            // Consume A through release even if it was already held for nitro when the offer appeared.
            if (overlay.screen==before && pc.IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) && joinOffered(overlay))
                menuKeys.AddUnique(EKeys::Gamepad_FaceButton_Bottom);
            return;
        }
        if (before == night::Screen::Garage && game.screen != before) {
            for (const FKey& key : {EKeys::Gamepad_LeftTriggerAxis,EKeys::Gamepad_RightTriggerAxis})
                if (axisHeld(pc,key)) menuKeys.AddUnique(key);
        }
        // A press the menu used must not pull the handbrake or light the nitro.
        // Whoever holds gas, brake or steering drives on at once.
        const bool map = before == night::Screen::Atlas || before == night::Screen::Routes;
        const bool photo = before == night::Screen::Photo, clock = before == night::Screen::Time;
        const bool turning = clock || map || (photo && !game.photoView());
        const int place = night::Keys::Menu | (map ? night::Keys::Atlas : photo ? night::Keys::Photo :
            clock ? night::Keys::Clock : before == night::Screen::Garage ? night::Keys::Garage : 0);
        for (const auto& [action, key, places] : keyMap.all) {
            if (!KeyMap::held(action) || !(places&night::Keys::Road) || !pc.IsInputKeyDown(key)) continue;
            // These steer a menu for as long as they are held, and photo mode reads them as if driving.
            const bool steers = keyMap.steers(key, place);
            if (steers && KeyMap::turns(action)) continue;
            if (steers && (turning || photo) ? turning : pc.WasInputKeyJustPressed(key) && keyMap.has(key, place)) menuKeys.AddUnique(key);
        }
    }

    // A held handbrake must not yaw the car, nor a held rudder lock its wheels on landing.
    void consumeRudder(const APlayerController& pc) {
        for (const FKey& key : {EKeys::Q,EKeys::E,EKeys::Gamepad_LeftShoulder,EKeys::Gamepad_RightShoulder})
            if (pc.IsInputKeyDown(key) && !keyMap.carrying(key)) menuKeys.AddUnique(key);
    }

    // Entering is a return to driving from a menu. Changed says that it is with another kind of vehicle.
    void updateDriveKeys(APlayerController& pc, bool entering, bool changed) {
        using namespace night;
        const bool driving = game.screen==Screen::Drive, flying = driving && game.pilot.active;
        // A car or boat drives on with what is held, but never with what was held for another vehicle.
        const bool consume = flying ? entering : driving && changed;
        if (consume) {
            // Consume the outgoing menu's confirm binding before switching layouts.
            for (const auto& bound : keyMap.all)
                if (bound.action==Action::Confirm && (bound.places&Keys::Menu) && pc.IsInputKeyDown(bound.key))
                    menuKeys.AddUnique(bound.key);
        }
        const bool jumping = driving && game.jumping();
        if (entering && driving && !jumping) keyMap.carried.Reset();
        const auto keys = flying ? game.keys.forFlight() : jumping ? game.keys.forJump() : game.keys;
        if (keyMap.from!=keys) keyMap.read(keys);
        if (jumping) {
            // A held trigger must not swallow a fresh W or S from the keyboard.
            const auto carried=[&](const FKey& key){return pc.IsInputKeyDown(key) && !pc.WasInputKeyJustReleased(key);};
            game.heldGas &= carried(EKeys::W) || carried(EKeys::Up);
            game.heldBrake &= carried(EKeys::S) || carried(EKeys::Down);
        }
        // The rudder, afterburner and trim keys can also change paint, move a pin or fly the photo camera.
        if (consume || (entering && driving && game.skipper.active))
            for (const FKey& key : {EKeys::Q,EKeys::E,EKeys::V}) if (pc.IsInputKeyDown(key)) menuKeys.AddUnique(key);
        if (entering && jumping) consumeRudder(pc);
        if (!consume) return;
        // Browsing, zooming or confirming must not steer or rotate a jet on entry or resume.
        for (const auto& bound : keyMap.all)
            if ((bound.places&Keys::Road) && KeyMap::held(bound.action) && pc.IsInputKeyDown(bound.key))
                menuKeys.AddUnique(bound.key);
        for (const FKey& key : {EKeys::Gamepad_LeftShoulder,EKeys::Gamepad_RightShoulder,keyMap.fireButton,flying ? keyMap.fireKey : EKeys::X})
            if (pc.IsInputKeyDown(key)) menuKeys.AddUnique(key);
        for (const FKey& key : {EKeys::Gamepad_LeftX,EKeys::Gamepad_LeftY,EKeys::Gamepad_LeftTriggerAxis,EKeys::Gamepad_RightTriggerAxis})
            if (axisHeld(pc,key)) menuKeys.AddUnique(key);
    }

    void driveStep(APlayerController* driver, float delta, night::Controls input) {
        using namespace night;
        const bool jumping=game.jumping();
        game.frame(delta,input);
        if (!driver || jumping==game.jumping()) return;
        // Swap bindings before the next input event, even if this was only part of a frame.
        const auto previous=keyMap.all;
        updateDriveKeys(*driver, false, false);
        for (const auto& bound : previous) {
            // Until release, keep a remapped pedal in its original role and suppress any other changed binding.
            if (!(bound.places&Keys::Road) || menuKeys.Contains(pedalInput(bound.key)) || keyMap.carrying(bound.key) ||
                !pedalHeld(*driver,bound.key) || keyMap.any(bound.action,Keys::Road,[&](const FKey& key){return key==bound.key;})) continue;
            if (!jumping && (bound.action==Action::Prev || bound.action==Action::Next)) keyMap.carried.Add(bound);
            else {
                menuKeys.AddUnique(bound.key);
                menuKeys.AddUnique(pedalInput(bound.key));
            }
        }
        consumeRudder(*driver);
        if (jumping) keyMap.carried.Reset();
    }

    bool acceptsInput() const {
        return isDrivingReplay() || !FSlateApplication::IsInitialized() || FSlateApplication::Get().IsActive();
    }

    night::V2 readLook(APlayerController& pc, float delta, bool changed) {
        using namespace night;
        // Slate inverts the controller's vertical axis before PlayerInput.
        V2 look{rawAxis(pc, EKeys::Gamepad_RightX), -rawAxis(pc, EKeys::Gamepad_RightY)};
        // Calm around the middle and quick at the edge. A push to the side that is not quite level hardly tips the view.
        const float push = stick(len(look), .12f, .95f);
        look = unit(look) * (lerp(push, push*push*push, .5f) * (game.paused() ? 1.f : 1.5f));
        look.y *= std::abs(unit(look).y);
        if (changed && !game.paused()) heldLook = true;
        if (len2(look) == 0) heldLook = false;
        if (heldLook) look = {};
        if (changed || (neutral && !game.paused()) || !started || (game.paused() && !game.previewing())) {
            pendingMouse = {};
            return {};
        }
        // Stick deflection is a rate. Mouse counts are a distance, shared
        // across the exact ticks due and retained until at least one runs.
        if ((game.screen != Screen::Garage && !game.setup()) || (isDrivingReplay() && pc.IsInputKeyDown(EKeys::RightMouseButton)))
            pendingMouse += V2{rawAxis(pc, EKeys::MouseX), rawAxis(pc, EKeys::MouseY)};
        const double elapsed = game.accumulator + std::min(delta, .125f);
        const float interval = game.paused() ? std::min(delta, .05f) :
            float(std::floor(elapsed / FixedDt)) * FixedDt;
        if (interval > 0) {
            look.x += pendingMouse.x * .12f / (150.f * interval);
            look.y += pendingMouse.y * .12f / (90.f * interval);
            pendingMouse = {};
        }
        return look;
    }

    void keyChanged(const FInputKeyEventArgs& event) {
        if (!acceptsInput()) return;
        if (event.Event == IE_Pressed) {
            if (event.Key.IsGamepadKey()) {
                keyboardPress = FKey();
                game.gamepad = true;
                if (const auto device = FInputDeviceRegistry::FindDescriptor(event.InputDevice))
                    game.playstation = device->InputDeviceName.ToString().StartsWith(TEXT("PS")); // PS4 or PS5 Wireless Controller.
            } else if (game.gamepad && (game.binding || !keyMap.plays(event.Key, game.place()))) keyboardPress = event.Key;
            if (game.binding) caught = event.Key;
        }
        // A complete click or drag can arrive between two controller ticks.
        if (game.paused() && event.Viewport && !event.IsSimulatedInput() &&
            (event.Key == EKeys::LeftMouseButton ||
             ((game.screen == night::Screen::Garage || game.setup()) && event.Key == EKeys::RightMouseButton))) {
            FIntPoint point;
            event.Viewport->GetMousePos(point);
            const night::V2 pixel{float(point.X),float(point.Y)};
            if (event.Event == IE_Pressed) pointerStart = pixel;
            if (event.Event == IE_Released) pointerEnd = pixel;
        }
        // Both edges belong to the same menu gesture. Replaying just the
        // release would spuriously apply the handbrake for part of a frame.
        // Wait for the controller snapshot to catch up before unmasking.
        if (event.Event == IE_Released && menuKeys.Contains(event.Key)) return;
        if (!started || neutral || game.paused() || !event.EventTimestamp ||
            (event.Event != IE_Pressed && event.Event != IE_Released)) return;
        const FKey& k = event.Key;
        // A quick tap on the guns, rudder, afterburner or boat trim can fit between two frames.
        const bool rudder=(game.pilot.active || game.jumping()) && (k==EKeys::Q || k==EKeys::E ||
                           k==EKeys::Gamepad_LeftShoulder || k==EKeys::Gamepad_RightShoulder);
        const bool flightButton=game.pilot.active && (k==EKeys::V || k==keyMap.fireKey || k==keyMap.fireButton || k==EKeys::Gamepad_FaceButton_Bottom);
        if (rudder || flightButton || (game.skipper.active && keyMap.trims(k)) || keyMap.all.ContainsByPredicate([&](const KeyMap::Bound& bound) {
                return bound.key == k && (bound.places&night::Keys::Road) && KeyMap::held(bound.action) &&
                       (k.IsGamepadKey() ? bound.action == night::Action::Handbrake : bound.action != night::Action::Reset);
            })) {
            // Mac timestamps keys at dispatch, just before simulation. Sample
            // their current state immediately, retaining taps within the batch.
            if (liveMac && !event.IsSimulatedInput()) {
                if (event.Event == IE_Pressed) keyPresses.AddUnique(k);
            } else transitions.Add(event);
        }
    }

    // In a plane or boat Select also is the engine, the brake or the nitro. At rest on the pad
    // letting go of it at once opens the garage, and holding it does what it does everywhere else.
    bool tapGarage(const APlayerController& pc, float dt) {
        using namespace night;
        if (game.paused() || game.mode()==Mode::Road ||
            (game.pilot.active && skyport::rotorcraft(game.pilot.plane.craft))) {
            padKey = FKey();
            return false;
        }
        const bool shortcut = keyboardShortcut(pc);
        keyMap.any(Action::Confirm, Keys::Menu, [&](const FKey& key) {
            if (!pc.WasInputKeyJustPressed(key) || (shortcut && !key.IsGamepadKey())) return false;
            // Whoever gives gas already is on the way out.
            padKey = game.nearbyGarage()>=0 && game.filtered.throttle==0 ? key : FKey();
            padHeld = 0;
            return true;
        });
        if (!padKey.IsValid()) return false;
        if (pc.IsInputKeyDown(padKey)) {
            padHeld += dt;
            return false;
        }
        padKey = FKey();
        if (padHeld>.25f) return false;
        game.parkCraft(); // The tap may have moved it a little.
        game.action(Action::Garage);
        return true;
    }

    // The music answers everywhere, whatever else the player does there.
    void readMusicKeys(const APlayerController& pc) {
        using namespace night;
        game.music.turning = {};
        if (game.binding || game.nameEntry || game.codeEntry || keyboardShortcut(pc)) return;
        const int place = game.place();
        for (const auto& bound : keyMap.all) {
            if (!Music::owns(bound.action) || !(bound.places&place) || (place==Keys::Road && menuKeys.Contains(bound.key))) continue;
            if (pc.WasInputKeyJustPressed(bound.key)) game.action(bound.action);
            if (!pc.IsInputKeyDown(bound.key)) continue;
            game.music.turning[0] += (bound.action==Action::MusicLouder) - (bound.action==Action::MusicQuieter);
            game.music.turning[1] += (bound.action==Action::CarsLouder) - (bound.action==Action::CarsQuieter);
        }
    }

    void readButtons(APlayerController& pc, float dt) {
        using namespace night;
        readMusicKeys(pc);
        // Wait for the same controller snapshot that will dispatch the key or click.
        // The name editor uses the actual device to distinguish arrows from the D-pad.
        if (keyboardPress.IsValid() && pc.WasInputKeyJustPressed(keyboardPress)) {
            keyboardPress = FKey();
            if (game.binding || !keyboardShortcut(pc)) padBeforeMenu = std::exchange(game.gamepad, false);
        }
        const auto inRoomMenu = [&] { return game.screen==Screen::Room || game.joining() || game.awaiting(); };
        const bool wasRoom = inRoomMenu();
        if (!bindKey(pc) && !menuInput(pc,dt) && !tapGarage(pc,dt)) buttons(pc, game, keyMap, overlay, menuKeys);
        // Play together can be reached by shortcut, by a pause row or by accepting an invite.
        // Borrowing the keyboard for that flow leaves the driver's controls in place.
        if (padBeforeMenu && (wasRoom || inRoomMenu())) game.gamepad = true;
        const bool pauseMenu = game.screen==Screen::Pause || (game.screen==Screen::Race && game.race.active && !game.race.finished());
        if (game.gamepad || (!pauseMenu && !pointerDown)) padBeforeMenu = false;
    }

    void readPadAxes(const APlayerController& pc) {
        // Mouse orbit also contributes to Controls::analog. Only a fresh stick or trigger
        // movement should take the hints back from a keyboard player.
        int i = 0;
        for (const FKey& key : {EKeys::Gamepad_LeftX,EKeys::Gamepad_LeftY,EKeys::Gamepad_RightX,EKeys::Gamepad_RightY,
                                EKeys::Gamepad_LeftTriggerAxis,EKeys::Gamepad_RightTriggerAxis}) {
            const float value = rawAxis(pc,key);
            const float threshold = key==EKeys::Gamepad_LeftTriggerAxis || key==EKeys::Gamepad_RightTriggerAxis ? .08f : .16f;
            auto& last = padAxes[i++];
            if (std::abs(value)<threshold*.5f) last = 0;
            else if (std::abs(value)>=threshold && value*last<=0) {
                last = value;
                game.gamepad = true;
            }
        }
    }

    // The key pressed for an action that waits for one does nothing else.
    bool bindKey(const APlayerController& pc) {
        if (!game.binding) caught = FKey();
        // Only once the controller has the press too, or its next picture takes it for a move in the menu.
        if (!caught.IsValid() || !pc.WasInputKeyJustPressed(caught)) return false;
        const FKey key = std::exchange(caught, FKey());
        if (key == EKeys::Escape || key == EKeys::Gamepad_Special_Right || key == EKeys::LeftMouseButton) {
            game.binding = false;
            return key != EKeys::LeftMouseButton; // A click already chooses something else.
        }
        const FKey& one = key == EKeys::RightShift ? EKeys::LeftShift : key == EKeys::RightAlt ? EKeys::LeftAlt : key;
        game.bindKey(TCHAR_TO_UTF8(*one.ToString()), key.IsGamepadKey());
        return true;
    }

    void typed(TCHAR letter) {
        const TCHAR text[]{letter,0};
        if (acceptsInput()) game.typeName(TCHAR_TO_UTF8(text));
    }

    // Preserve steering and pedal taps shorter than a display frame. The normal
    // simulation accumulator still integrates the entire drive at 120 Hz.
    float advanceToLastKey(APlayerController& driver, night::V2 look, float delta, uint64 previous,
                           TConstArrayView<FInputKeyEventArgs> events, bool gasTrigger) {
        keyPresses.RemoveAll([&](const FKey& key) {
            return driver.IsInputKeyDown(key) || !driver.WasInputKeyJustReleased(key);
        });
        if (!previous || inputStart <= previous || (events.IsEmpty() && keyPresses.IsEmpty())) return delta;
        const float duration = FMath::Min(delta,.125f);
        const float tapEnd = keyPresses.IsEmpty() ? 0.f : FMath::Min(duration,night::FixedDt);
        float applied = 0;
        const double clock = game.room.clock;
        const auto advance = [&](float until, night::Controls controls) {
            // A timestamped key can split one display frame across physics
            // ticks. Each slice still needs the current radio controls.
            controls.gasTrigger = gasTrigger;
            if (!game.transmitter.name.empty()) transmitter.update(game,controls,true,0.f);
            // The room's clock is for the end of the whole frame.
            game.room.clock = clock-(duration-until);
            driveStep(&driver, until-applied, controls);
            applied = until;
        };
        auto applyTap = [&](float until, TConstArrayView<FInputKeyEventArgs> later) {
            const float end = FMath::Min(until,tapEnd);
            if (end > applied) advance(end, readControls(driver, look, game, keyMap, menuKeys, later, keyPresses));
        };
        for (int32 i=0; i<events.Num(); ++i) {
            const auto& key = events[i];
            if (key.EventTimestamp <= previous) continue;
            const uint64 cycles = key.EventTimestamp - previous;
            const double elapsed = key.IsSimulatedInput() ? FPlatformTime::ToSeconds64(cycles)
                : duration * (double(cycles) / double(inputStart-previous));
            const float until = FMath::Min(duration, float(elapsed));
            applyTap(until, events.RightChop(i));
            if (until <= applied) continue;
            advance(until, readControls(driver, look, game, keyMap, menuKeys, events.RightChop(i)));
        }
        applyTap(duration, {});
        game.room.clock = clock;
        return duration-applied;
    }

    bool isDrivingReplay() const {
#if !UE_BUILD_SHIPPING
        return playback.IsValid();
#else
        return false;
#endif
    }

    bool isAutomated() const {
        return isDrivingReplay() || FApp::IsUnattended() ||
            FParse::Param(FCommandLine::Get(), TEXT("RenderOffscreen")) ||
            (FSlateApplication::IsInitialized() && FSlateApplication::Get().IsRenderingOffScreen());
    }

    void syncPointer(APlayerController* driver, UGameViewportClient* client) const {
        if (!driver || !client) return;
        // FInputModeGameOnly overrides the engine's offscreen DoNotLock safeguard.
        const bool automated = isAutomated();
        const bool capture = !automated && acceptsInput() && (!game.paused() || game.screen == night::Screen::Photo);
        if (capture) {
            driver->bShowMouseCursor = false;
            driver->SetInputMode(FInputModeGameOnly());
        } else {
            driver->bShowMouseCursor = true;
            if (!automated)
                driver->SetInputMode(FInputModeGameAndUI().SetLockMouseToViewportBehavior(
                    EMouseLockMode::DoNotLock).SetHideCursorDuringCapture(false));
            // UE skips button-down delivery on a live game viewport with NoCapture.
            // Keep the cursor visible and release the drag as soon as the button is up.
            client->SetMouseCaptureMode(automated ? EMouseCaptureMode::NoCapture :
                                                    EMouseCaptureMode::CaptureDuringMouseDown);
            client->SetMouseLockMode(EMouseLockMode::DoNotLock);
            client->SetHideCursorDuringCapture(false);
            client->SetIgnoreInput(false);
        }
    }

    void updatePhoto(APlayerController* driver) {
        if (!pendingPhoto.IsEmpty() && !FScreenshotRequest::IsScreenshotRequested()) {
            if (IFileManager::Get().FileSize(*pendingPhoto) > 0) {
                lastPhoto = MoveTemp(pendingPhoto);
                game.notify("Photo saved     "+std::string(game.key(night::Action::ShowPhoto,night::Keys::Photo))+"  Show in Finder");
            } else {
                game.notify("Could not save photo");
            }
            pendingPhoto.Reset();
        }
        if (!isAutomated() && game.screen == night::Screen::Photo && driver && !lastPhoto.IsEmpty() &&
            keyMap.any(night::Action::ShowPhoto, night::Keys::Photo, [&](const FKey& key) {
                return (key.IsGamepadKey() || !keyboardShortcut(*driver)) && driver->WasInputKeyJustPressed(key);
            })) {
            FPlatformProcess::ExploreFolder(*FPaths::ConvertRelativePathToFull(lastPhoto));
        }
        if (game.requestPhoto && !FScreenshotRequest::IsScreenshotRequested()) {
            FScreenshotRequest::RequestScreenshot(TEXT("The Racing Project"), false, true, false, FIntRect(), true);
            pendingPhoto = FScreenshotRequest::GetFilename();
            if (pendingPhoto.IsEmpty()) game.notify("Could not save photo");
            game.requestPhoto = false;
        }
    }
};

bool UNightspanViewport::InputChar(FViewport* InViewport, int32 ControllerId, TCHAR Character) {
    Typed.ExecuteIfBound(Character);
    return Super::InputChar(InViewport, ControllerId, Character);
}

static const FString Releases = TEXT("https://github.com/Jsze30/racing-project/releases");

static void checkForUpdate(const TSharedRef<FNightspanRuntime>& runtime) {
    // Being offline is normal. Keep the engine's own warnings about it out of the log.
    UE_SET_LOG_VERBOSITY(LogHttp, Error);
    const auto request = FHttpModule::Get().CreateRequest();
    request->SetVerb(TEXT("GET"));
    request->SetURL(Releases + TEXT("/latest"));
    request->SetHeader(TEXT("User-Agent"), TEXT("Nightspan"));
    // macOS would otherwise return GitHub's year-long visitor cookie and add the system languages.
    request->SetHeader(TEXT("Cookie"), TEXT(""));
    request->SetHeader(TEXT("Accept-Language"), TEXT("en"));
    request->SetTimeout(10.f);
    request->OnProcessRequestComplete().BindSPLambda(runtime,
        [&state = runtime.Get()](FHttpRequestPtr, FHttpResponsePtr response, bool succeeded) {
            FString tag, current;
            FEngineVersion latest, installed;
            if (succeeded && response && EHttpResponseCodes::IsOk(response->GetResponseCode()) &&
                response->GetEffectiveURL().Split(Releases + TEXT("/tag/v"), nullptr, &tag) &&
                GConfig->GetString(TEXT("/Script/MacRuntimeSettings.MacRuntimeSettings"), TEXT("VersionInfo"),
                                   current, GEngineIni) &&
                FEngineVersion::Parse(tag, latest) && FEngineVersion::Parse(current, installed) &&
                FEngineVersion::GetNewest(latest, installed, nullptr) == EVersionComparison::First)
                state.game.updateAvailable = state.updateNotice = true;
        });
    request->ProcessRequest();
}

ANightspanGameMode::ANightspanGameMode() {
    DefaultPawnClass = ANightspanPawn::StaticClass();
    HUDClass = ANightspanHUD::StaticClass();
}

void ANightspanGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) {
    // The empty engine map has no PlayerStart. Our road graph owns the garage pose.
    if (!NewPlayer->GetPawn()) {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if (auto* Car = GetWorld()->SpawnActor<ANightspanPawn>(Params)) NewPlayer->Possess(Car);
    }
}

ANightspanPawn::ANightspanPawn() {
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("RoadReference")));
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("DriverLens"));
    Camera->SetupAttachment(GetRootComponent());
    Camera->bUsePawnControlRotation = false;
    Camera->bLockToHmd = false;
    Camera->SetConstraintAspectRatio(false);
    Camera->bOverrideAspectRatioAxisConstraint = true;
    Camera->AspectRatioAxisConstraint = AspectRatio_MaintainXFOV;
    SetActorEnableCollision(false);
}

void ANightspanPawn::BeginPlay() {
    Super::BeginPlay();
    Runtime = MakeShared<FNightspanRuntime>();
    FString Version;
    if (GConfig) GConfig->GetString(TEXT("/Script/MacRuntimeSettings.MacRuntimeSettings"), TEXT("VersionInfo"), Version, GEngineIni);
    Runtime->game.records.version = TCHAR_TO_UTF8(*Version);
    if (GConfig && !Runtime->isDrivingReplay()) {
        checkForUpdate(Runtime.ToSharedRef());
        if (!Runtime->isAutomated()) {
            loadPreferences(Runtime->game);
            Runtime->keyMap.read(Runtime->game.keys);
        }
        int32 fixed = -1;
        if (GConfig->GetInt(TEXT("Nightspan"), TEXT("FixedMinute"), fixed, GGameUserSettingsIni) &&
            fixed >= 0 && fixed < 1440) {
            Runtime->game.setMinuteOfDay(fixed);
            Runtime->game.timeFixed = true;
        }
        double weatherPhase = -1;
        if (GConfig->GetDouble(TEXT("Nightspan"), TEXT("FixedWeatherPhase"), weatherPhase, GGameUserSettingsIni) &&
            weatherPhase >= 0 && std::isfinite(weatherPhase)) {
            Runtime->game.weather.seek(weatherPhase);
            Runtime->game.weather.fixed = true;
        }
        for (int i = 0; i < night::ModelCount; ++i) {
            int32 finish = 0;
            if (GConfig->GetInt(TEXT("Nightspan"), *paintKey(i), finish, GGameUserSettingsIni) &&
                finish >= 0 && finish < night::FinishCount) Runtime->game.finishes[i] = finish;
        }
        for (const auto Craft : {night::Mode::Plane, night::Mode::Boat}) for (int i = 0; i < night::Game::craftCount(Craft); ++i) {
            int32 Livery = 0;
            if (GConfig->GetInt(TEXT("Nightspan"), *craftKey(Craft,i), Livery, GGameUserSettingsIni) &&
                Livery >= 0 && Livery < night::LiveryCount) Runtime->game.liveries[int(Craft)][i] = Livery;
            FString Last;
            if (GConfig->GetString(TEXT("Nightspan"), craftSetting(Craft), Last, GGameUserSettingsIni) &&
                Last == craftName(Craft,i)) Runtime->game.craftIndex[int(Craft)] = i;
        }
        if (!Runtime->isAutomated())
            Runtime->game.records.open(TCHAR_TO_UTF8(*IFileManager::Get().ConvertToAbsolutePathForExternalAppForWrite(
                *(FPaths::ProjectSavedDir() / TEXT("Records")))));
    }
    DisplayFont = night::host::createFont(this);
    auto* Driver = Cast<APlayerController>(GetController());
    if (Driver) {
        Runtime->syncPointer(Driver, GetWorld()->GetGameViewport());
        Driver->SetViewTarget(this);
    }
    UpdateLens(Driver, true);
    if (FSlateApplication::IsInitialized()) {
        FSlateApplication::Get().OnApplicationActivationStateChanged().AddWeakLambda(
            this, [this](bool active) {
                if (!active) {
                    if (Runtime && Runtime->liveMac) Runtime->discardPadInput = true;
                    SuspendDrive();
                }
                if (Runtime) night::host::capFrames(Runtime->game.quality, active);
                if (Runtime && !Runtime->isDrivingReplay())
                    Runtime->syncPointer(Cast<APlayerController>(GetController()), GetWorld()->GetGameViewport());
            });
    }
    if (auto* Viewport = GetWorld()->GetGameViewport()) {
        Viewport->OnBeginDraw().AddSP(Runtime.ToSharedRef(), &FNightspanRuntime::beforeDraw, Viewport);
        Viewport->OnInputKey().AddSP(Runtime.ToSharedRef(), &FNightspanRuntime::keyChanged);
        if (auto* Letters = Cast<UNightspanViewport>(Viewport)) Letters->Typed.BindSP(Runtime.ToSharedRef(), &FNightspanRuntime::typed);
#if PLATFORM_MAC && !WITH_EDITOR
        if (!Runtime->isAutomated()) {
            Runtime->liveMac = true;
            FCoreDelegates::OnSamplingInput.AddWeakLambda(this, [this] {
                if (!Runtime || !FSlateApplication::IsInitialized()) return;
                auto& Slate = FSlateApplication::Get();
                if (Slate.IsProcessingInput()) {
                    Runtime->discardPadInput = true;
                    return;
                }
                if (!Runtime->inputWindow.IsValid()) {
                    const auto* Client = GetWorld()->GetGameViewport();
                    if (const auto Window = Client ? Client->GetWindow() : nullptr) {
                        Runtime->inputWindow = Window;
                        Window->GetOnWindowDeactivatedEvent().AddSP(Runtime.ToSharedRef(), &FNightspanRuntime::windowDeactivated);
                    }
                }
                const auto Platform = Slate.GetPlatformApplication();
                const auto focused = [&] {
                    return Platform && Runtime->started && Slate.IsActive() && !Slate.GetActiveModalWindow() &&
                           gameWindowActive(GetWorld()->GetGameViewport());
                };
                const bool ready = !Runtime->scene || Runtime->scene->ready();
                // Drain driving events before the world tick, then recheck focus in case the window changed.
                if (ready && !Runtime->game.paused() && focused())
                    Platform->ProcessDeferredEvents(Slate.GetDeltaTime());
                if (!Runtime) return;
                // Focus can leave and return between polls. Drop that queue before accepting menu or driving input.
                if (std::exchange(Runtime->discardPadInput, false) && focused())
                    Runtime->transmitter.updateGamepad(Runtime->game, false, false);
                const bool sampling = focused();
                if (!sampling) Runtime->discardPadInput = true;
                // Keep a reporting Nano connected while the streets load, without forwarding its input.
                Runtime->transmitter.updateGamepad(Runtime->game, sampling, Platform && Platform->IsGamepadAttached(), !ready);
                // The default UE slot can still carry the last PlayStation controller's descriptor.
                if (Runtime->transmitter.gamepad()) Runtime->game.playstation = false;
            });
        }
#endif
    }
    if (FApp::CanEverRender()) {
        Runtime->lighting = night::host::createLighting(this, Camera, Runtime->game.quality);
        Runtime->scene = night::host::createScene(this, Runtime->game);
    }
    Runtime->audio = night::host::createAudio(this);
    const auto& Map = *Runtime->game.city;
    UE_LOG(LogTemp, Display, TEXT("Nightspan opened Port Sable, %d roads, %.1f km, %d lots, %s"),
           int32(Map.roads.size()), Map.centerlineMeters / 1000., int32(Map.lots.size()),
           Runtime->game.quality == night::Quality::High ? TEXT("High") : TEXT("Core"));
}

void ANightspanPawn::EndPlay(const EEndPlayReason::Type Reason) {
#if PLATFORM_MAC && !WITH_EDITOR
    FCoreDelegates::OnSamplingInput.RemoveAll(this);
    if (const auto Window = Runtime ? Runtime->inputWindow.Pin() : nullptr)
        Window->GetOnWindowDeactivatedEvent().RemoveAll(Runtime.Get());
#endif
    if (FSlateApplication::IsInitialized())
        FSlateApplication::Get().OnApplicationActivationStateChanged().RemoveAll(this);
    if (auto* Viewport = GetWorld()->GetGameViewport()) {
        Viewport->OnBeginDraw().RemoveAll(Runtime.Get());
        Viewport->OnInputKey().RemoveAll(Runtime.Get());
    }
    Runtime.Reset();
    Super::EndPlay(Reason);
}

void ANightspanPawn::SuspendDrive() {
    if (!Runtime || Runtime->isDrivingReplay()) return;
    if (!Runtime->game.paused()) Runtime->game.action(night::Action::Pause);
    Runtime->neutral = true;
    Runtime->game.binding = false;
    Runtime->pointerDown = Runtime->dragging = false;
    Runtime->pendingMouse = {};
    Runtime->heldLook = true;
    Runtime->transitions.Reset();
    Runtime->keyPresses.Reset();
    Runtime->keyboardPress = FKey();
    Runtime->inputStart = 0;
}

void ANightspanPawn::UpdateLens(APlayerController* Driver, bool Cut) {
    const night::Game& Game = Runtime->game;
    const auto Lens = Game.camera();
    const auto P = Game.visible().p;
    SetActorLocation(FVector(P.x, P.y, P.z) * 100.);
    Camera->SetWorldLocationAndRotation(FVector(Lens.p.x,Lens.p.y,Lens.p.z) * 100.,
        FRotator(night::degrees(Lens.pitch), night::degrees(Lens.yaw), night::degrees(Lens.roll)));
    int32 Width = 0, Height = 0;
    if (Driver) Driver->GetViewportSize(Width, Height);
    const float Aspect = Width && Height ? float(Width)/Height : 16.f/9.f;
    float Ratio = std::max(1.25f, Aspect);
    GarageOffsetX = 0;
    const float Units = 720.f * std::max(1.f,Aspect);
    if (const float RightEdge = Game.panelEdge(Units); RightEdge > 0) {
        GarageOffsetX = -RightEdge / Units;
        // Allow the widest neutral orbit plus twelve units on either side.
        Ratio = std::max(Ratio,.95f*Units/(Units-RightEdge-24.f));
    }
    Camera->SetAspectRatio(Aspect);
    Camera->SetFieldOfView(night::degrees(2.f * std::atan(std::tan(night::radians(Lens.fov * .5f)) * Ratio)));
    if (Cut && Driver && Driver->PlayerCameraManager) Driver->PlayerCameraManager->SetGameCameraCutThisFrame();
}

void ANightspanPawn::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult) {
    Super::CalcCamera(DeltaTime,OutResult);
    OutResult.OffCenterProjectionOffset.X=GarageOffsetX;
}

void ANightspanPawn::Tick(float DeltaSeconds) {
    Super::Tick(DeltaSeconds);
    if (!Runtime) return;
    auto* Driver = Cast<APlayerController>(GetController());
    auto& State = *Runtime;
    auto& Game = State.game;
    const auto OldCamera = Game.camera();
    const auto OldQuality = Game.quality;
    const int OldAppIcon = Game.appIcon;
    const auto OldHandling = Game.handling;
    const auto OldTraffic = Game.traffic.density;
    const int OldConvergence = Game.convergence;
    const bool OldArrows = Game.friendArrows;
    const bool OldBarricades = Game.race.barricades;
    const float OldCars = Game.music.cars;
    const std::pair OldMusic{Game.music.shown,Game.music.started};
    const int OldVibration = Game.vibration.strength;
    const auto OldName = Game.room.mine;
    const auto OldKeys = Game.keys;
    const auto OldScreen = Game.screen;
    const auto OldTime = Game.localSeconds;
    const auto OldWeather = Game.weather.phase;
    const auto OldView = Game.shownView(), OldLensView = Game.lastView;
    const bool OldGridView = Game.gridView();
    const bool WasLookingBack = Game.filtered.lookBack;
    const auto OldCar = Game.player.model;
    const auto OldOwn = Game.ownModel;
    const auto OldFinishes = Game.finishes;
    const auto OldLiveries = Game.liveries;
    const auto OldCraft = Game.craftIndex;
    float AudioDelta = DeltaSeconds;
    const bool Ready = !State.scene || State.scene->ready();
    const bool WasPaused = Game.paused();
    const auto WasMode = Game.mode();
    if (!Ready && !State.isAutomated()) {
        night::Controls ignored;
        State.transmitter.update(Game,ignored,false,DeltaSeconds);
    }
    State.loading = Ready ? 0.f : State.loading + DeltaSeconds;
    State.room.receive(Game);
    if (Ready) {
        const uint64 PreviousInput = State.inputStart;
        State.inputStart = FPlatformTime::Cycles64();
        auto Events = MoveTemp(State.transitions);
        night::Controls Input;
        float Step = DeltaSeconds;
        bool PlayerInput = true;
#if !UE_BUILD_SHIPPING
        if (State.playback) {
            PlayerInput = State.playback->usePlayerInput();
            State.playback->frame(Game, Step, Input, State.inputStart);
            AudioDelta = Step;
        }
#endif
        bool AcceptInput = State.acceptsInput();
        if (State.liveMac && FSlateApplication::IsInitialized()) {
            // A different window can take focus while the app is still active.
            // Drop accumulated relative motion and any active drag on that edge.
            AcceptInput = AcceptInput && gameWindowActive(GetWorld()->GetGameViewport());
            if (State.windowFocused && !AcceptInput) {
                State.discardPadInput = true;
                SuspendDrive();
            }
            State.windowFocused = AcceptInput;
        }
        if (Driver && PlayerInput && AcceptInput) {
            // Focus loss or a phone can pause a flight between keyboard polls.
            if ((Game.pilot.active || Game.jumping()) && Game.paused()) State.updateDriveKeys(*Driver, false, false);
            const auto Platform = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetPlatformApplication() : nullptr;
            const bool Connected = State.transmitter.gamepad() || (Platform && Platform->IsGamepadAttached());
            if (!State.discardPadInput && (Connected || State.isDrivingReplay())) State.readPadAxes(*Driver);
            State.readButtons(*Driver,Step);
            State.updateMenuKeys(*Driver, OldScreen);
            State.updateDriveKeys(*Driver, OldScreen!=Game.screen || WasMode!=Game.mode(), WasMode!=Game.mode());
            const auto Look = State.readLook(*Driver, Step, OldScreen != Game.screen || OldView != Game.shownView());
            Input = readControls(*Driver, Look, Game, State.keyMap, State.menuKeys);
            if (FSlateApplication::IsInitialized()) {
                // Only an unmasked trigger can establish pedal rest. Of replays, only -NightKeys feeds these axes.
                const FKey& Gas = State.keyMap.gas;
                Input.gasTrigger = (Connected || State.isDrivingReplay()) && !Game.paused() && !Game.pilot.active &&
                    ((Gas == EKeys::Gamepad_RightTrigger && !State.menuKeys.Contains(EKeys::Gamepad_RightTriggerAxis)) ||
                     (Gas == EKeys::Gamepad_LeftTrigger && !State.menuKeys.Contains(EKeys::Gamepad_LeftTriggerAxis)));
                // The Nano reader closes while unfocused. Only a focused poll can confirm removal.
                if (!State.discardPadInput) {
                    if (!Connected && !State.isDrivingReplay()) State.padAxes = {};
                    if (State.pad && !Connected) {
                        Game.gamepad = Game.playstation = State.padBeforeMenu = false;
                        SuspendDrive();
                    }
                    // Lying aside while somebody plays on the keyboard, it may switch itself off.
                    State.pad = Connected && (Game.gamepad || State.padBeforeMenu || rawAxis(*Driver,EKeys::Gamepad_RightTriggerAxis)>.02f ||
                                              rawAxis(*Driver,EKeys::Gamepad_LeftTriggerAxis)>.02f);
                }
            }
            if (State.neutral) {
                // Space can confirm Resume. Still check the physical throttle trigger.
                const bool MenuSpace = Game.pilot.active && State.menuKeys.Contains(EKeys::SpaceBar);
                const auto Physical = readControls(*Driver,{},Game,State.keyMap,{&EKeys::SpaceBar,MenuSpace ? 1 : 0});
                const float Pitch = Game.pilot.active ? Input.pitch : Physical.pitch;
                State.neutral = Physical.throttle>0 || Physical.brake>0 || Physical.steer!=0 || Pitch!=0 || Physical.rudder!=0 ||
                                Input.handbrake || Physical.reset || Physical.lookBack;
                // A return from another app or a disconnected controller must
                // never advance the car while its steering and brakes are masked.
                constexpr auto ReleaseControls = "Release driving controls, then resume";
                if (State.neutral && !Game.paused()) {
                    Game.action(night::Action::Pause);
                    Game.notify(ReleaseControls);
                } else if (!State.neutral && OldScreen == night::Screen::Pause && Game.notice == ReleaseControls) {
                    Game.noticeTime = 0;
                }
                Input = {};
            } else if (!Game.paused() && OldScreen == Game.screen && WasMode==Game.mode()) {
                const float BeforeKeys = Step;
                Step = State.advanceToLastKey(*Driver, Look, Step, PreviousInput, Events, Input.gasTrigger);
                // A key release, takeoff or landing earlier in this frame can change the final bindings.
                if (Step < BeforeKeys && Game.mode()==night::Mode::Road) {
                    const bool GasTrigger=Input.gasTrigger;
                    Input=readControls(*Driver, Look, Game, State.keyMap, State.menuKeys);
                    Input.gasTrigger=GasTrigger;
                }
            }
        }
        const auto ModeBeforePhone = Game.mode();
        const bool PausedBeforePhone = Game.paused();
        State.phone.update(Game, State.overlay, Input, PlayerInput && AcceptInput && !State.neutral);
        if (const bool Changed = ModeBeforePhone != Game.mode();
            !Game.paused() && (Changed || PausedBeforePhone) && Driver && PlayerInput && AcceptInput)
            State.updateDriveKeys(*Driver, true, Changed);
        if (!State.isAutomated()) State.transmitter.update(Game, Input, PlayerInput && AcceptInput && !State.neutral && !WasPaused, DeltaSeconds);
        State.spotify.update(Game, AcceptInput, State.isAutomated());
        State.driveStep(Driver, Step, Input);
        if (State.updateNotice && !Game.paused() && Game.noticeTime <= 0) {
            Game.notify("Update available");
            State.updateNotice = false;
        }
        if (!State.started) {
            UE_LOG(LogTemp, Display, TEXT("Nightspan ready to drive"));
            State.started = true;
        }
    } else if (Game.room.together()) {
        // Friends don't wait while the streets around a new place load.
        Game.loading = true;
        Game.frame(DeltaSeconds, {});
        Game.loading = false;
    }
    if (Driver) State.vibrate(*Driver, Ready, DeltaSeconds);
    State.room.send(Game);
    State.pointerStart.Reset();
    State.pointerEnd.Reset();
    State.keyPresses.Reset();
    if (!Ready) {
        State.transitions.Reset();
        State.keyboardPress = FKey();
        State.pendingMouse = {};
        State.inputStart = 0;
    }
    if (Game.requestQuit) {
        FPlatformMisc::RequestExit(false);
        return;
    }
    if (std::exchange(Game.requestCopy,false) && Game.room.coded()) {
        FPlatformApplicationMisc::ClipboardCopy(*FString::ConstructFromPtrSize(Game.room.code.data(), Game.room.code.size()));
        Game.notify("Code copied");
    }
    if (std::exchange(Game.requestPaste,false)) {
        FString Text;
        FPlatformApplicationMisc::ClipboardPaste(Text);
        Game.paste(TCHAR_TO_UTF8(*Text.Left(64)));
    }
    if (Game.requestUpdate) {
        FPlatformProcess::LaunchURL(*(Releases + TEXT("/latest/download/The-Racing-Project-Mac.dmg")), nullptr, nullptr);
        Game.requestUpdate = false;
    }
    if (OldScreen != Game.screen) {
        State.pointerDown = State.dragging = false;
        Game.pointer = {-1,-1};
        State.syncPointer(Driver, GetWorld()->GetGameViewport());
    }
    if (State.liveMac) State.appIcons.updateDock(Game.appIcon);
    const bool iconChanged = State.liveMac && OldAppIcon != Game.appIcon;
    const bool clockSet = OldScreen == night::Screen::Time && Game.screen != OldScreen;
    if (OldHandling!=Game.handling && !State.isAutomated()) State.tuningChanged=true;
    const bool saveTuning=State.tuningChanged && (!State.pointerDown || OldScreen!=Game.screen);
    if (OldCars!=Game.music.cars && !State.isAutomated()) State.carsChanged=true;
    const bool saveCars=State.carsChanged && !State.pointerDown && !Game.music.turning[1];
    const bool volumeChanged=OldTraffic!=Game.traffic.density && !State.isAutomated();
    const bool convergenceChanged=OldConvergence!=Game.convergence && !State.isAutomated();
    const bool arrowsChanged=OldArrows!=Game.friendArrows && !State.isAutomated();
    const bool barricadesChanged=OldBarricades!=Game.race.barricades && !Game.race.active && !State.isAutomated();
    const bool musicChanged=OldMusic!=std::pair{Game.music.shown,Game.music.started} && !State.isAutomated();
    const bool vibrationChanged=OldVibration!=Game.vibration.strength && !State.isAutomated();
    const bool nameChanged=OldName!=Game.room.mine && !State.isAutomated();
    const bool ownChanged=OldOwn!=Game.ownModel && !State.isAutomated();
    const bool craftChanged=(OldLiveries!=Game.liveries || OldCraft!=Game.craftIndex) && !State.isAutomated();
    const bool keysChanged=OldKeys!=Game.keys && !State.isAutomated();
    if ((iconChanged || OldQuality != Game.quality || OldFinishes != Game.finishes || craftChanged || clockSet || saveTuning || saveCars || volumeChanged || convergenceChanged || arrowsChanged || barricadesChanged || musicChanged || vibrationChanged || nameChanged || ownChanged || keysChanged) &&
        GConfig && !State.isDrivingReplay()) {
        if (saveTuning) {
            GConfig->SetInt(TEXT("Nightspan"),TEXT("HandlingScale"),HandlingScale,GGameUserSettingsIni);
            for (int i=0; i<night::Handling::Count; ++i)
                GConfig->SetInt(TEXT("Nightspan"),UTF8_TO_TCHAR(night::Handling::ranges[i].key.data()),
                                Game.handling.at(i),GGameUserSettingsIni);
            State.tuningChanged=false;
        }
        if (saveCars) {
            GConfig->SetInt(TEXT("Nightspan"),TEXT("CarSound"),int(std::lround(100*Game.music.cars)),GGameUserSettingsIni);
            State.carsChanged=false;
        }
        if (volumeChanged)
            GConfig->SetInt(TEXT("Nightspan"),TEXT("Traffic"),int(Game.traffic.density),GGameUserSettingsIni);
        if (convergenceChanged)
            GConfig->SetInt(TEXT("Nightspan"),TEXT("GunConvergence"),Game.convergence,GGameUserSettingsIni);
        if (arrowsChanged)
            GConfig->SetBool(TEXT("Nightspan"),TEXT("FriendArrows"),Game.friendArrows,GGameUserSettingsIni);
        if (barricadesChanged)
            GConfig->SetBool(TEXT("Nightspan"),TEXT("Barricades"),Game.race.barricades,GGameUserSettingsIni);
        if (musicChanged) {
            GConfig->SetBool(TEXT("Nightspan"),TEXT("MusicBar"),Game.music.shown,GGameUserSettingsIni);
            GConfig->SetBool(TEXT("Nightspan"),TEXT("MusicStarted"),Game.music.started,GGameUserSettingsIni);
        }
        if (vibrationChanged)
            GConfig->SetInt(TEXT("Nightspan"),TEXT("Vibration"),Game.vibration.strength,GGameUserSettingsIni);
        if (nameChanged)
            GConfig->SetString(TEXT("Nightspan"),TEXT("Name"),UTF8_TO_TCHAR(Game.room.mine->c_str()),GGameUserSettingsIni);
        if (ownChanged)
            GConfig->SetInt(TEXT("Nightspan"),TEXT("Vehicle"),int(Game.ownModel),GGameUserSettingsIni);
        if (keysChanged) for (const int device : {night::Keys::Keyboard, night::Keys::Gamepad}) for (int i=0; i<night::Keys::Count; ++i) {
            // Only what the player chose, so a later version can add actions.
            const auto Key = Game.keys.now[device][i];
            if (Key == night::Keys::rows()[i].standard[device].key) GConfig->RemoveKey(TEXT("Nightspan"),*keySetting(device,i),GGameUserSettingsIni);
            else GConfig->SetString(TEXT("Nightspan"),*keySetting(device,i),*FString::ConstructFromPtrSize(Key.data(),Key.size()),GGameUserSettingsIni);
        }
        if (clockSet) {
            GConfig->SetInt(TEXT("Nightspan"), TEXT("FixedMinute"),
                            Game.timeFixed ? Game.minuteOfDay() : -1, GGameUserSettingsIni);
            GConfig->SetDouble(TEXT("Nightspan"), TEXT("FixedWeatherPhase"),
                               Game.weather.fixed ? Game.weather.phase : -1., GGameUserSettingsIni);
        }
        if (iconChanged)
            GConfig->SetInt(TEXT("Nightspan"), TEXT("AppIcon"), Game.appIcon, GGameUserSettingsIni);
        if (OldQuality != Game.quality)
            GConfig->SetBool(TEXT("Nightspan"), TEXT("High"), Game.quality == night::Quality::High, GGameUserSettingsIni);
        for (int i = 0; i < night::ModelCount; ++i)
            if (OldFinishes[i] != Game.finishes[i])
                GConfig->SetInt(TEXT("Nightspan"), *paintKey(i), Game.finishes[i], GGameUserSettingsIni);
        if (craftChanged) for (const auto Craft : {night::Mode::Plane, night::Mode::Boat}) {
            const int Kind = int(Craft);
            for (int i = 0; i < night::Game::craftCount(Craft); ++i)
                if (OldLiveries[Kind][i] != Game.liveries[Kind][i])
                    GConfig->SetInt(TEXT("Nightspan"), *craftKey(Craft,i), Game.liveries[Kind][i], GGameUserSettingsIni);
            // A boat edit must not overwrite a saved aircraft that is temporarily unavailable.
            if (OldCraft[Kind] != Game.craftIndex[Kind])
                GConfig->SetString(TEXT("Nightspan"), craftSetting(Craft), *craftName(Craft,Game.craftIndex[Kind]), GGameUserSettingsIni);
        }
        GConfig->Flush(false, GGameUserSettingsIni);
    }
    const auto Lens = Game.camera();
    const float CutDistance=6.f+night::len(Game.player.velocity)*night::clamp(DeltaSeconds,0.f,.125f);
    const bool Cut = !Ready || (OldScreen != Game.screen && !Game.results()) || OldLensView != Game.lastView ||
                     OldGridView != Game.gridView() || OldCar != Game.player.model || WasMode != Game.mode() ||
                     WasLookingBack != Game.filtered.lookBack ||
                     (OldScreen == night::Screen::Time && (OldTime != Game.localSeconds || OldWeather != Game.weather.phase)) ||
                     (Game.pilot.active
                        ? night::len2(Lens.p-OldCamera.p)>100.f*100.f
                        : std::abs(night::wrapAngle(Lens.yaw-OldCamera.yaw))>night::Pi*.5f ||
                          night::len2(Lens.p-OldCamera.p)>CutDistance*CutDistance);
    UpdateLens(Driver, Cut);
    if (State.scene) {
        State.scene->update(Game, State.lighting->settled(), DeltaSeconds);
        Game.people.seen = State.scene->onFoot().seen;
        Game.people.homes = State.scene->onFoot().homes;
        State.lighting->update(Game, State.scene->vehicleLights(), State.scene->streetLights(), State.scene->surroundings(), DeltaSeconds);
    }
    if (State.audio) State.audio->update(Game, AudioDelta);
    // The button that opened photo mode must not show the last photo too.
    State.updatePhoto(State.acceptsInput() && OldScreen == Game.screen ? Driver : nullptr);
}

void ANightspanPawn::DrawInstruments(UCanvas* Target) const {
    if (!Runtime || !Target || !DisplayFont || !Runtime->pendingPhoto.IsEmpty()) return;
    const float W = Target->SizeX, H = Target->SizeY;
    if (Runtime->scene && !Runtime->scene->ready()) {
        night::Canvas Welcome{W,H,{}};
        Welcome.rect({}, {W,H}, 0x050a11);
        // A short wait is a cut to black. Words would only flash up.
        if (!Runtime->started || Runtime->loading > .4f) {
            const auto district = night::zoneName(night::zoneAt(Runtime->game.player.p.xy()));
            const float titleHeight = std::min(.067f*H, .10f*W);
            Welcome.text({.5f*W, .507f*H-titleHeight}, Runtime->started ? district : std::string_view("THE RACING PROJECT"),
                         titleHeight, 0xf1eddf, night::Align::Center);
            const int minute = Runtime->game.minuteOfDay();
            const FString location = FString::Printf(TEXT("PORT SABLE     %02d:%02d"), minute / 60, minute % 60);
            Welcome.text({.5f*W, .55f*H}, TCHAR_TO_UTF8(*location), .022f*H, 0xe9a85a, night::Align::Center);
        }
        night::host::drawCanvas(Target, Welcome, DisplayFont);
        return;
    }
    TConstArrayView<UTexture2D*> Icons;
    if (Runtime->game.screen == night::Screen::AppIcon) Icons = Runtime->appIcons.previews();
    if (Runtime->overlay.width == W && Runtime->overlay.height == H)
        night::host::drawCanvas(Target, Runtime->overlay, DisplayFont, Runtime->spotify.covers(), Icons);
    else
        night::host::drawCanvas(Target, night::drawInterface(Runtime->game, W, H), DisplayFont, Runtime->spotify.covers(), Icons);
}

void ANightspanHUD::DrawHUD() {
    Super::DrawHUD();
    if (!PlayerOwner) return;
    if (auto* Car = Cast<ANightspanPawn>(PlayerOwner->GetPawn())) Car->DrawInstruments(Canvas);
}

# Driving controls on macOS

Use UE 5.9 [Enhanced Input](https://dev.epicgames.com/documentation/en-us/unreal-engine/enhanced-input-in-unreal-engine) for both Mac tiers and feed the same timestamped demands to the [fixed-step simulation](handling.md).
These defaults are proposals, with no hardware measurements yet.

## Driving

Add one driving context through `UEnhancedInputLocalPlayerSubsystem::AddMappingContext` and bind actions with `UEnhancedInputComponent::BindAction`.
Each key below uses the [`EKeys::` prefix](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/InputCore/EKeys).

| Action | QWERTY or arrows | Gamepad |
| --- | --- | --- |
| Steer left / right | `A` / `D` or `Left` / `Right` | `Gamepad_LeftX` |
| Throttle | `W` or `Up` | `Gamepad_RightTriggerAxis` |
| Brake | `S` or `Down` | `Gamepad_LeftTriggerAxis` |
| Handbrake / bike rear brake | `LeftShift` | `Gamepad_LeftShoulder` |
| Toggle drive / reverse while stopped | `R` | `Gamepad_FaceButton_Left` |
| Change view | `C` | `Gamepad_FaceButton_Top` |
| Look around | `Mouse2D` | `Gamepad_Right2D` |
| Pause | `Escape` | `Gamepad_Special_Right` |

- Combine aliases per direction before subtracting left from right so opposite keys cancel even with both layouts held.
  Apply the [250 ms steering rise and 120 ms return](experience.md) once in simulation time, bypassing keyboard ramps for analog steering.
- Give each pedal its own `Axis1D` from 0 to 1 so the driver can overlap throttle and brake.
  Bind continuous values on [`Triggered`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/EnhancedInput/ETriggerEvent), clear on `Completed` or `Canceled`, and toggle views on `Started`.
- Start [`UInputModifierDeadZone`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/EnhancedInput/UInputModifierDeadZone) at 0.08 to 1.00 axial for steering, 0.02 to 1.00 per trigger and 0.12 to 1.00 radial for look.
  Expose the lower thresholds separately because suppressing drift also costs fine control.
  Treat stick look as angular speed and mouse movement as displacement.

## Pause and recovery

- On [`UGameViewportClient::LostFocus`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UGameViewportClient) or active pad disconnect via [`GetOnInputDeviceConnectionChange()`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/ApplicationCore/IPlatformInputDeviceMapper), pause, stop feedback and clear queued and smoothed inputs.
  Enable [`bShouldFlushPressedKeysOnViewportFocusLost`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UInputSettings) and require explicit resume after Command-Tab or reconnect.
- Remove the driving context, call [`SetInputMode_UIOnlyEx`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/UMG/UWidgetBlueprintLibrary) and focus Resume.
  Let the widget handle arrows or D-pad, Enter or bottom face to accept, and Escape or right face to back out.
  Restore `SetInputMode_GameOnly` and re-add driving with [`bIgnoreAllPressedKeysUntilRelease`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/EnhancedInput/FModifyContextOptions) so accepting cannot apply the handbrake.
  After input resumes, sample each bound analog axis with [`GetInputAnalogKeyState`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/APlayerController) and ignore held pedals or steering until neutral.

## Controllers

- [Microsoft](https://learn.microsoft.com/en-us/windows/win32/xinput/getting-started-with-xinput) leaves out 24% around the middle of the left stick, 27% of the right one and 12% of the triggers for old and worn pads.
  Measured sticks rest closer to the middle, a [DualSense](https://gamepadla.com/stick_tracer/cdd08c86400e172a/) within 1.7%, and miss a true circle by 6 to [7%](https://gamepadla.com/xbox-core-controller.html).
- A stick that is let go [swings past its middle](https://github-wiki-see.page/m/ZadenRB/OpenGCC_Firmware/wiki/Joystick-Snapback) for some milliseconds.
- Forza Horizon limits the lock at speed on a controller, which its players [notice from 30 mph](https://forums.forza.net/t/speed-sensitive-steering/50586), and has [dead zones at both ends and a linearity](https://support.forza.net/hc/en-us/articles/4409761195923-FH5-Wheel-Setup-and-Tuning) to set.
- Gran Turismo 7 sets [how quickly the front wheels follow](https://gran-turismo.com/gb/gt7/manual/drivingoption/04) and always [smooths a little](https://gtplanet.net/forum/threads/joypad-steering-needs-to-have-an-option-to-turn-off-damping.405174).
- Assetto Corsa players [settle near a power of 2](https://steamcommunity.com/app/805550/discussions/0/3597842130165786834) with a filter, and a [script for BeamNG](https://gist.github.com/ikt32/207027cc29f1869a43f6ccef054e3845) limits how quickly the wheels turn.
- No source gives numbers for Grand Theft Auto or Asphalt.

## RC transmitters

- [EdgeTX over USB](https://github.com/EdgeTX/edgetx/blob/main/radio/src/usb_joystick.cpp) is a game pad with 8 axes from 0 to 2047 on X, Y, Z, Rx, Ry, Rz, slider and dial and 24 buttons, in the order of its channels, sent after every run of its mixer.
  Its [descriptor](https://github.com/EdgeTX/edgetx/blob/main/radio/src/targets/common/arm/stm32/usbd_desc.c) says 0x1209, 0x4F54 and the radio's name with "Joystick".
- [ExpressLRS over Bluetooth](https://github.com/ExpressLRS/ExpressLRS/blob/master/src/lib/BLE/devBLE.cpp) is "ELRS Joystick", in version 3 "ExpressLRS Joystick", with 8 axes from 0 to 32767 and 8 buttons.
  Channels 1 to 8 arrive on X, Y, Ry, Rz, Z, Rx and two sliders with the same usage, so identify an axis by its place in the report.
  In version 3 they are X, Y, Rx, Ry, Z and Rz, since [its library](https://github.com/lemmingDev/ESP32-BLE-Gamepad/blob/v0.5.2/BleGamepad.h) takes them in another order.
  Extended limits run past the declared range and wrap around.
- The [Bluetooth of the radio itself](https://github.com/EdgeTX/edgetx/blob/main/radio/src/bluetooth.cpp) links a trainer and is no joystick.
- Apple's GameController leaves plain joysticks out, so read them with IOHID.
  macOS asks for Input Monitoring only where a device [is marked](https://github.com/apple-oss-distributions/IOHIDFamily/blob/main/IOHIDFamily/IOHIDDevice.cpp) as a keyboard, mouse or trackpad, but [already when it is looked at closely](https://github.com/apple-oss-distributions/IOHIDFamily/blob/main/IOHIDLib/IOHIDDeviceClass.m).
  Read the mark from the registry first.
  The App Sandbox lets nothing be read without `com.apple.security.device.hid`, which covers cable and Bluetooth and asks the player nothing.
- A virtual joystick for tests [needs an entitlement](https://github.com/apple-oss-distributions/IOHIDFamily/blob/main/IOHIDFamily/IOHIDResourceUserClient.cpp) from Apple, even for an administrator.

## Rebinding and prompts

- Enable [`bEnableUserSettings`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/EnhancedInput/UEnhancedInputDeveloperSettings) and register the driving context once with [`UEnhancedInputUserSettings::RegisterInputMappingContext`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/EnhancedInput/UEnhancedInputUserSettings) so bindings stay editable while paused.
  Give each direction a stable mapping name and keep alternate keyboard and pad slots distinct.
- Capture buttons with [`UInputKeySelector`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/UMG/UInputKeySelector) and offer compatible axes in a separate list.
  Offer a swap on conflict, preserve a way back and pass the selected [mapping, slot, device and key](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/EnhancedInput/FMapPlayerKeyArgs) to `MapPlayerKey`.
  Surface failure tags before saving, then [request a rebuild](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/EnhancedInput/IEnhancedInputSubsystemInterface) and call `AsyncSaveSettings` on success.
- Refresh prompts from the [active profile](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/EnhancedInput/UEnhancedPlayerMappableKeyProfil-) on [`ControlMappingsRebuiltDelegate`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/EnhancedInput/UEnhancedInputLocalPlayerSubsyst-) and [`UCommonInputSubsystem::OnInputMethodChanged`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/CommonInput/UCommonInputSubsystem).
  Ignore stick noise and use plain button positions for unknown pads.

## Fullscreen and feedback

- Offer [`EWindowMode::WindowedFullscreen`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/ApplicationCore/EWindowMode__Type) and a resizable window via [`UGameUserSettings`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UGameUserSettings).
  After `ApplyResolutionSettings`, call `ConfirmVideoMode` on acceptance or `RevertVideoMode` and reapply on a 15-second timeout.
  Measure actual Retina output because 75% [scene resolution](https://dev.epicgames.com/documentation/en-us/unreal-engine/screen-percentage-with-temporal-upscale-in-unreal-engine) depends on the viewport and can exceed the [rendering budgets](rendering.md).
- Anchor speed and gear inside the lower safe margin and show directions only while routing.
  Use a [Shortest Side DPI curve](https://dev.epicgames.com/documentation/en-us/unreal-engine/dpi-scaling-in-unreal-engine) plus adjustable text size, keeping HUD scale independent of scene resolution.
  Check that the longest district name clears the instruments at 1280×720 and stays inside the safe area on taller Mac displays.
- [Apple supports pairing](https://support.apple.com/en-us/111099) Xbox and PlayStation pads, and UE 5.9 plays [force feedback](https://dev.epicgames.com/documentation/en-us/unreal-engine/force-feedback-in-unreal-engine) on them with Core Haptics, one player for each handle.
  Send it through [`PlayDynamicForceFeedback`](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/APlayerController) in every picture, because `APlayerController` writes its own values each tick.
  Its first call with a controller starts the haptic engine, and those zeros let that happen before the first crash.
  One vibration ends after 30 s, so leave one picture without any after 25 s.
  Verify simultaneous trigger travel, reconnect and rumble separately over USB and Bluetooth in packaged builds at 30 and 60 FPS.

Study [SDL's separate handle and trigger checks](https://github.com/libsdl-org/SDL/blob/1c9049e0e89b8492e4d90af4fe588eef1250c393/src/joystick/apple/SDL_mfijoystick.m#L924-L932) against [Apple's supported localities](https://developer.apple.com/documentation/gamecontroller/gcdevicehaptics/supportedlocalities).
Keep SDL as a [zlib-licensed reference](https://github.com/libsdl-org/SDL/blob/1c9049e0e89b8492e4d90af4fe588eef1250c393/LICENSE.txt) to avoid a second input backend.
Use installed [Unreal APIs](https://www.unrealengine.com/en-US/eula/unreal) and publish only original mappings, response curves, feedback effects and HUD artwork.

# Development playback

Pass these arguments to a non-Shipping build of The Racing Project.
Only `-NightDrive=<name>` enables playback.
The host supplies inputs before each game frame, including while running in the background.

```text
-NightDrive=default -NightFrames=0,30,90
-NightDrive=bridge -NightTime=18:30 -NightFixed=1 -NightFrames=0,60,120
-NightDrive=hero -NightWeather=AfterRain -NightWeatherFixed=1 -NightPace=180 -NightLeadIn=240 -NightFrames=0,60
-NightDrive=garage -NightFrames=15,45,75,105,135,165,195,225,255,285
-NightDrive=hero -NightVehicle=P1 -NightFPS=60 -NightLength=480 -NightMovie
-NightDrive=highbank -NightVehicle=Porsche -NightFrames=0,60
-NightDrive=bridge -NightVehicle=SVJ -NightCamera=cockpit -NightFrames=90
-NightDrive=default -NightKeys=0.M,14.LeftMouseButton,36.LeftMouseButton,50.F -NightPointer=12.550.500,34.400.520 -NightFrames=20,42,60
-NightDrive=tunnel -NightCamera=cockpit -NightHUD=0 -NightWarmup=360 -NightFrames=90
```

## Drives

| Name | Behavior |
| --- | --- |
| `default` or `westquay` | Leave the West Quay garage from rest. |
| `bridge` | Climb the high bridge eastbound. |
| `hero` | Drive west toward the skyline on the high bridge with the HUD off. |
| `tunnel` | Drive east inside Bay Tunnel. |
| `crown` or `lantern` | Head east on Crown Approach or Lantern Road. |
| `highbank` | Follow the pass toward the overlook. |
| `road` | Select the road by `-NightRoad=271`, lane from the inside by `-NightLane=0`, distance in meters by `-NightStation=140` and direction by `-NightForward=1` or `0`. |
| `tour` | Drive the 164-checkpoint, 51-mile (81 km) DriveLab itinerary under rendering load, with traffic recruitment off. |
| `garage` | Use `-NightGarage` values 0 through 6 for road garages, `-NightGarage=7` for [Hangar 3](#fly-a-plane) or `-NightGarage=8` for West Quay Dock. |
| `atlas` or `pause` | Hold the selected screen open. |
| `route` | Open routes, select Breakwater at one second, confirm at two seconds, then drive. |

Road drives use steering and pedals to follow the current lane for short shots.
They do not navigate turns or stop for signals.
The tour follows a planned lane through all ten districts and stops at the ferry.
Use `-NightLength=7200 -NightFPS=60` to time just the first two minutes.
It shares the route and steering logic with DriveLab and samples the controls once per displayed frame.
The standalone lab samples at every physics tick and also checks individual wheel loads and gate crossings.

## Fly a plane

Without custom input, garage playback previews one vehicle per second and confirms the last selection.
To [fly a plane](../../README.md#flying), start at Hangar 3 and supply the menu and flight keys.
This example selects the F-22 Raptor and starts it on the pad outside the hangar.

```text
-NightDrive=garage -NightGarage=7 -NightFPS=30 -NightTime=14:30 -NightFixed=1 -NightWeather=Clear -NightWeatherFixed=1 -NightTraffic=0 -NightKeys=3.G,8.F,12.One,23.SpaceBar -NightFrames=19,31 -NightTake=hangar
```

On the hangar pad, `G` opens the garage on your current vehicle.
Press `F` for **Planes**, `One` to select the plane and `SpaceBar` to confirm **Fly**.
After the confirm tap ends, add a longer `SpaceBar` press to `-NightKeys` to accelerate straight ahead.
Add later frames to `-NightFrames` to find the takeoff prompt.
At that frame, start holding `W` and keep `SpaceBar` down through liftoff.
Release `W` to level out and `SpaceBar` for idle.
Use `S` to lower the nose, `A` or `D` to bank and `Q` or `E` to yaw.
Hold `Down` to cut thrust and brake on the ground or in the air.
Away from the large pad outside Hangar 3, `G` opens the atlas and `Escape` resumes the flight.
After taxiing back onto the pad, stop and tap `G` or `SpaceBar` to reopen the garage.

On a controller, use `Gamepad_RightTriggerAxis` for variable thrust, `Gamepad_LeftTriggerAxis` for braking and `Gamepad_LeftX` to steer or bank.
A negative `Gamepad_LeftY` pulls up and a positive value lowers the nose.
Use `Gamepad_LeftShoulder` and `Gamepad_RightShoulder` for yaw.

## Repeat the handling checks in Unreal

Build the [Development app](../../README.md#build-for-mac) first.
From the project root, run the [packaged driving check](../../Tools/DriveLab/turns.py) with Python 3.

```sh
python3 Tools/DriveLab/turns.py
```

The script covers the original six vehicles on two turns, from Quay Boulevard onto Terminal Road and downhill on Highbank Pass.
It has no runs for the P1, Mission S or Aventador SVJ.
The keyboard runs use 120 Hz key events on High and the analog runs use 30 Hz steering and pedal samples on Core.
All 24 drives use 1280×720 offscreen Metal rendering with sound off.
The script obtains the game's input directory from the first replay in each pair and removes its temporary CSV after the second.
It checks for a clean exit, all expected frames, zero emergency resets and a moving vehicle in the correct exit lane at the expected elevation.
The analog samples enter the simulation after device processing, so this check cannot detect a controller mapping problem.

## Options

| Switch | Meaning |
| --- | --- |
| `-NightVehicle=Kestrel` | Use the vehicle name or its slot in the full garage, from 1 through 56. For example, `-NightVehicle=23` selects the Chiron Super Sport. |
| `-NightCamera=chase` | Start in chase, cockpit or nose view. |
| `-NightPlane=0,1` | Start in free flight at the launch point of the second course for the first aircraft. Both indices start at zero. |
| `-NightBoat=5,-385,86,16` | Start in the sixth boat at a water position in metres with a heading in degrees. |
| `-NightHUD=0` | Hide instruments, or use 1 to show them. |
| `-NightTime=18:30` | Set the starting local time in `HH:MM` format, from `00:00` through `23:59`, with two ASCII digits per field. |
| `-NightFixed=1` | Hold local time constant, or use `0` to let it advance while driving. |
| `-NightWeather=Rain` | Start with `Clear`, `Cloudy`, `Drizzle`, `Rain` or `AfterRain` in any letter case. |
| `-NightWeatherFixed=1` | Hold the weather constant, or use `0` to let it change while driving. |
| `-NightPace=180` | Give the lane driver a whole-number speed target from 10 to 350 km/h, including during lead-in. |
| `-NightWarmup=300` | Wait this many frames after scene readiness with zero simulation delta, including zero to skip. |
| `-NightFPS=30` | Set the simulation step per rendered frame to 1/30 or 1/60 second using 30 or 60. |
| `-NightLeadIn=120` | Drive for 120 frames after the stationary warmup, before measuring or capturing anything. |
| `-NightFrames=0,29,59` | Capture selected frames, counting from zero on the first step after warmup. |
| `-NightMovie` | Save every playback frame as a viewport PNG. |
| `-NightBitmap` | Use uncompressed BMP for captures to skip PNG compression during recording. Allow about 32 MB per frame at 4K. |
| `-NightTake=westbound` | Put captures inside a named subfolder using up to 64 letters, digits, dashes or underscores. |
| `-NightMix -NonRealtimeAudio` | Save the packaged Development game's stereo output as `Mix.wav` beside the captures on drives up to 30 seconds. |
| `-NightLength=240` | Set the total playback frame count, including all requested frames. |
| `-NightRoom=Host` | Open a [room](../../README.md#play-together) and log its code, or enter a room with `-NightRoom=` and the code, running in real time instead of fixed steps. |
| `-NightInput=drive.csv` | Read one input row per playback frame from `Saved/Inputs/drive.csv` instead of using scripted controls and menu actions. |
| `-NightDrive=garage -NightKeys=0.G,8.Seven,18.SpaceBar,35.W.90` | Open the garage, select the P1, confirm and hold the throttle for 90 frames. |
| `-NightPointer=12.550.500,34.400.520` | Move the in-game pointer to 55% across and 50% down on frame 12, then 40% across and 52% down on frame 34. |

By default, local time starts at `00:40` and advances 24 seconds per second of driving, wrapping at midnight.
You can set and freeze local time and weather independently for this run.
For example, `-NightTime=18:30 -NightFixed=1 -NightWeather=Drizzle -NightWeatherFixed=0` lets the weather change at dusk.
Traffic, vehicle physics and elapsed simulation time keep running even with both settings fixed.
Playback rejects empty or malformed time, weather and pace values.

Without `-NightPace`, the lane driver follows the road limit up to 90 km/h, targets 25.2 km/h on the garage apron and uses at most 80% throttle.
With a target, the driver can use full throttle, but acceleration, grip, traffic and vehicle limits still determine actual speed.
For key and CSV drives, the target applies only during the automatic lead-in.
The tour uses its own speed plan throughout.

Use `-NightKeyHz=120` to specify key positions and durations in physics ticks when comparing the same drive across frame rates.
This dispatches timestamped input events within each rendered frame.
Capture frame numbers and run length stay in displayed frames.

Key events use `frame.UnrealKeyName` with an optional duration at the same rate.
Taps last one input interval.
The viewport passes events to the normal player controller, so allow a frame for the result.
With both a CSV drive and a key sequence, keys take over after the last row.
Key sequences replace scripted menu actions, so include `0.M` to open the atlas.
Pointer samples use `frame.x.y` in viewport thousandths from the top left (0 to 1000 per axis).
They use displayed frames even with `-NightKeyHz=120` and leave the system cursor alone.
Pair them with `LeftMouseButton` in `-NightKeys` to click or hold across samples to drag.
Use `F` to set or clear a route and `SpaceBar` to teleport from the map or save a photo.
With the default road controls, press `Q` or `Gamepad_RightShoulder` to repair a car or bike in place.
On the road, holding `S` through a stop engages reverse, while a CSV brake sample only brakes unless its row is marked `keyboard`.
For a burnout, start at rest in drive and hold `W` and `S` together.

For a stick, trigger or mouse axis, use `start.key.duration.amount` with the key rate equal to the frame rate.
For example, `-NightKeys=0.Gamepad_RightTriggerAxis.120.40,30.Gamepad_LeftX.25.-35` holds 40% throttle and steers left at 35% for 25 frames.
For a quick launch on a fast model, start at rest with the trigger released, then set `Gamepad_RightTriggerAxis` to 100.
A CSV throttle value does not count as a trigger pull.
Mouse amounts are counts per frame, so `-NightKeys=0.O,12.MouseX.60.10` orbits the photo camera by 600 counts.
Mouse counts range from -8192 to 8192 and pad percentages range from -100 to 100.
Each continuous stroke lasts up to one minute.
Simulated input cannot verify OS focus changes or a physical keyboard or controller.

Use headerless CSV with the columns `steer,throttle,brake,handbrake,nitro,keyboard,reset` in this order.
The last four are 0 or 1 and may be left out.
A 1 in `keyboard` treats the row as held keys instead of an analog pad.
An absolute path also works when the packaged app can read it.
On a sandboxed Mac, put the file under `Inputs` in the app's own `Saved` directory alongside `Captures`.
Steering ranges from -1 to 1 with positive right, and pedals range from 0 to 1.
The default length is the CSV row count or the last requested key release or image, including that frame.
For example, `-NightKeys=0.W.60` needs at least 61 frames at the default key rate because the release happens on frame 60.
Without a length, inputs or requested frames, most drives last eight seconds.
Garage playback defaults to 58 seconds and the tour allows up to two hours.
Pointer samples alone do not extend a run.
An explicit length may shorten CSV playback.

Captures go to `Saved/Captures/<lowercase-drive-name>/000000.png` and subsequent frame numbers.
Repeating a drive replaces matching files and leaves other frame numbers untouched.
Use a rendering viewport for captures and omit both capture switches for telemetry alone.
For an audio check, use `-NightMix -NonRealtimeAudio` with audio enabled.
The mixer advances by the simulation step at either frame rate and writes complete stereo buffers, so the file can differ from the drive by one audio buffer.
Measure frame pacing separately without `-NightMix`, which synchronizes the audio and game threads.
Without captures, the final render line reports wall-clock frame intervals, including the time to wait for the frame cap.
The late count measures intervals more than 25% over the active preset's frame budget.
The ten longest intervals include the road, tour gate, world position and engine frame number.
For an interval ending at `end=N`, capture frame `N-1` with the same drive settings to see the location.
The thread and GPU timers are the latest available samples and can refer to different frames.
Times of `-1` indicate unavailable readings.
Use the samples to find a location to investigate, without adding overlapping times together.
The game logs spawn details and completed motion once per playback second and at the end, then quits after the last requested image.
The startup and `NightDrive completed` lines include the current clock and freeze state, for example `localTime=18:30 fixed=1`.
Each `NightDrive completed` line also reports the current weather preset, `weatherFixed`, cloud cover, rain intensity, road wetness and weather cycle phase in seconds.
When supplied, `pace` gives the requested lane driver target in km/h and `speed` remains the measured speed.
Elapsed wall time includes capture overhead and excludes warmup.

## Landing page footage

Refresh footage only when requested.
The Mac button follows the latest release independently of the videos.
Build the [Development app](../../README.md#build-for-mac) and install FFmpeg with `libx264`, the `setts` bitstream filter and `ffprobe`.
Run [`./Tools/Build/reel.sh`](../../Tools/Build/reel.sh) from the project root.
To use a different Development build, set `NIGHTSPAN_APP` to the path of its `.app` bundle.

The script records 15 highlights at native speed with the HUD and audio off.
Both cuts run for 2,105 frames (about 35.08 seconds at 60 fps).
Each highlight lasts at most 150 frames (2.5 seconds).
The five night scenes are `metropolis`, `neon`, `runway`, `summit` and `vector`.
Each `shot` line gives the name, drive, automatic lead-in, first saved frame, saved frame count and total playback length, then the desktop and phone bitrates in Mb/s and the game's options.
Frame zero comes after the lead-in.
Only the selected frames go into `-NightFrames`, while `-NightLength` lets scripted inputs finish after recording stops.
For example, `glasswater` saves frames 54 through 203 and keeps playing through frame 217 to release the throttle.
The capture settings disable dynamic resolution, anti-aliasing, motion blur and the road motion effect.
Unreal's `-NoWrite` option keeps the recording resolution out of the player's settings.

The desktop cut uses 3840×2160 captures for 2560×1440 video.
The 1536×1728 phone cut uses eight separate 2160×2430 captures for `rosso`, `fastbend`, `metropolis`, `speedway`, `pursuit`, `summit`, `glasswater` and `vector`.
For the other seven shots, it crops the center 1920×2160 from the desktop capture.
Both versions of `runway` share one capture, with a tighter 2880×1620 crop around the Corsair on desktop.
Both versions of `pursuit` use a tighter crop to keep the guardrail posters out of frame.
Both cuts use identical frame numbers.

Each view of `rosso` comes from one continuous capture of frames 17 through 166.
The video opens with frames 60 through 166 and ends with frames 17 through 59, so the loop advances directly from frame 59 to 60.
Each poster comes from the uncompressed frame 60 of its own view.

The script encodes each segment in two passes with x264 and verifies the results before removing the source bitmaps.
The largest capture needs about 3.48 GiB for raw frames.
It joins the 16 segments without recompression and verifies the 60 Hz clock, keyframes at every cut and a 95 MB limit per video.
Review `drive.mp4`, `drive-mobile.mp4`, `poster.jpg` and `poster-mobile.jpg` in the new `Saved/Gameplay/take-*` directory.
The script leaves `Site/` untouched.

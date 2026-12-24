# Nightspan

[![Drive through Port Sable in Nightspan](Site/poster.jpg)](https://racing-project-gamma.vercel.app/)

Nightspan is a single-player, open-world driving game for Apple silicon Macs.
You have the keys to seven cars and two motorcycles in [Port Sable, 2096](docs/design/port-sable.md).
Explore eight districts and about 72 miles of roads, from Bay Tunnel to the switchbacks of Highbank Pass.

**[Build for Mac](#build-for-mac)** with Unreal Engine 5.9 and Xcode.
The download is source only.

[Watch gameplay](https://racing-project-gamma.vercel.app/) · [First drive](#first-drive) · [Time and weather](#time-and-weather) · [Controls](#controls)

## First drive

You start in the Kestrel R at West Quay Garage.
Hold **W** to accelerate, steer with **A** and **D**, and brake with **S**.
Keep holding **S** after you stop to reverse, then hold **W** to drive forward again.
On a controller, use **RT** for power, the **left stick** to steer and **LT** to brake.

Ease left onto Ferry Street and open the [City atlas](#city-atlas) with **M** or **D-pad right**.
Select **Highbank** and press **Space** or **A** to follow directions to the old beacon.

## City atlas

Pick one of eight district waypoints or click anywhere on the map to drop a custom pin.
Pins snap to a clear stretch of road, even if you click a building or the harbor.
Choose **Set route** to drive there or **Teleport** to arrive at rest.

| Action | Keyboard and mouse | Xbox controller |
| --- | --- | --- |
| Browse districts | W / S | D-pad up / down |
| Zoom out / in | Scroll wheel or A / D | LT / RT |
| Pan | Drag or use arrow keys | Left stick |
| Pin the center of the map | E | Y |
| Fit the city or route | Home | Click right stick |
| Set route or confirm **Clear route** | Space | A |
| Teleport to the selection | F | X |

## Time and weather

A full day takes one hour of driving.
Clouds and rain move in on their own schedule.
Roads stay slick after the rain stops and regain grip as they dry.

Press **T** while driving or choose **Time & weather** in the pause menu.
In photo mode, press **T** or **Y** to adjust the scene without losing your framing.

| Action | Keyboard | Xbox controller |
| --- | --- | --- |
| Switch between Time of day and Weather | Tab | X |
| Change the hour or choose weather | A / D or left / right | D-pad left / right |
| Adjust time in five-minute steps | S / W or down / up | D-pad down / up |
| Freeze or resume the selected setting | Space | A |
| Go back | Esc | B |

Weather options are **Clear**, **Cloudy**, **Drizzle**, **Rain** and **After rain**.
For a rainy sunset, freeze the clock at 18:00, then switch to **Weather** and select **Rain**.
Leave weather on **Changing** to watch the rain clear or freeze it too.
When you leave the menu, Nightspan saves each **Fixed** setting for your next drive.

## Controls

| Action | Keyboard and mouse | Xbox controller |
| --- | --- | --- |
| Accelerate, brake, steer | W, S, A / D or arrows | RT, LT, left stick |
| Reverse or drive | Hold S or W through the stop | Release RT, stop, hold LT and tap X |
| Handbrake | Space | A |
| Camera, look around, rear view | C, mouse, hold R | Y, right stick, hold RB |
| [Garage](#garage) | G or 1 to 9 | D-pad up |
| [City atlas](#city-atlas) or Routes | M or Tab | D-pad right for atlas |
| Navigate menus and confirm | WASD or arrows, Space | D-pad, A |
| Repair in place | Q | Pause > Repair vehicle |
| Recover on the road and repair | Hold Backspace for one second | Hold D-pad left for one second |
| [Time and weather](#time-and-weather) | T | Pause menu, or Y in photo mode |
| Photo mode, capture | P, Space | D-pad down, A |
| Orbit, adjust distance, change lens | Mouse, W / S, A / D | Right stick, triggers, LB / RB |
| Show this session's last photo in Finder | F in photo mode | X in photo mode |
| Toggle instruments, switch graphics | H, F6 | Pause menu |
| Pause, go back | Esc | Menu or B |

## Garage

Press **G** or **D-pad up** anywhere on the road.
Use **W / S** or D-pad up / down to browse and **A / D** or D-pad left / right to preview seven paint finishes.
Hold the right mouse button and drag, or use the right stick to look around the vehicle.
Choose **Drive** to save the color for that vehicle or go back to discard the preview.

| Vehicle | What to try |
| --- | --- |
| Kestrel R | Ease off before a bend, then feed power back to the rear wheels. |
| Alba GT | Lift off the throttle to slow down with regenerative braking. |
| Vesper 12 | Watch the airbrake rise under hard braking above 56 mph. |
| Halcyon | Accelerate through a bend as the electric motors shift torque between the rear wheels. |
| Kite 900 | Lean into the switchbacks on Highbank Pass. |
| Wraith | Ride through Bay Tunnel in cockpit view and listen to the electric motor. |
| McLaren P1 | Watch the rear wing extend at speed and tilt forward under braking. |
| Porsche Mission S | Ease the rear-drive concept out of a tight Highbank bend. |
| Lamborghini Aventador SVJ | Launch the all-wheel-drive V12 on a long Kiln straight. |

The P1, Mission S and Aventador SVJ are [unofficial models](docs/design/hypercars.md) with original geometry.
Mission S dimensions and performance are estimates.

## Build for Mac

Install [Unreal Engine 5.9](https://www.unrealengine.com/download) and full Xcode.
Open Xcode once to finish setup, select it under Settings > Locations > Command Line Tools and install the [Metal Toolchain](https://developer.apple.com/documentation/xcode/downloading-and-installing-additional-xcode-components).

Unzip the [Mac source](https://github.com/Jsze30/racing-project/archive/refs/heads/main.zip) and open Terminal in `racing-project-main`, the folder containing `Nightspan.uproject`.
If you installed Unreal outside `/Users/Shared/Epic Games/UE_5.9`, first run `export UE_ROOT="/path/to/UE_5.9"` with the absolute path to the folder that contains `Engine`.
Build and open the optimized game with one command.

```sh
/bin/bash Tools/Build/mac.sh Shipping && open Artifacts/Shipping/Mac/Nightspan.app
```

The build signs and verifies the app locally for this Mac.
After that, open `Artifacts/Shipping/Mac/Nightspan.app` directly to play.
For recorded inputs and performance measurements, run `/bin/bash Tools/Build/mac.sh Development` to build `Artifacts/Development/Mac/Nightspan.app`.

## Editing Port Sable

The Unreal Editor opens on the empty Entry level.
Press Play after building to see the city.
The game constructs the [road network](Source/Nightspan/Drive/NSRoads.cpp) and [building lots](Source/Nightspan/Drive/NSLots.cpp) at startup, then [streams the scenery](Source/Nightspan/Host/NSScene.cpp) around the vehicle.
To tune a ride, start with the [vehicle specifications](Source/Nightspan/Drive/NSCatalog.cpp) and [suspension and tire model](Source/Nightspan/Drive/NSDynamics.cpp).

## Driving and performance

The simulation advances at 120 Hz, independently of display rate.
Tire grip, weight transfer, suspension travel, motorcycle lean and collisions all use the same [road network](docs/design/roads.md).
Crashes can dent panels and scrape paint.
Hard hits can break tires, dislodge a hood or start a fire.
Damage affects steering, grip and power until you repair with Q.
In the pause menu you can set steering from 20% to 400% and crash damage from 0% to 400%.
A higher steering setting increases cornering authority on a bike once it is leaning.
At walking speed the front fork turns and the bike stays upright.

The first launch selects High on Macs with 24 GB of memory or more and Core on smaller Macs.
Press F6 to switch and save the preset.
High caps the frame rate at 60 FPS and Core at 30 FPS.
Core lowers 3D resolution, shadow detail and reflections and disables motion blur.
Both presets keep the instruments at display resolution and use the same city, traffic and handling.

Run `./Tools/DriveLab/run.sh` with a C++20 compiler for the handling checks and two 39-mile simulation drives.
After a Development build, `python3 Tools/DriveLab/turns.py` repeats the [24 packaged driving checks](docs/design/playback.md#repeat-the-handling-checks-in-unreal) for the original six vehicles.

[Research](docs/research/) · [Design](docs/design/) · [Art and audio sources](docs/sources/) · [Mac release notes](docs/research/release.md)

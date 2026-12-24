# Nightspan

[![The Vesper crossing High Bridge toward Port Sable](Site/poster.jpg)](https://racing-project-gamma.vercel.app/)

The board at West Quay still says the last ferry leaves at 00:40.
Twenty-eight years ago, someone bricked up the ramp.
Tonight you have the keys to everything in the garage.

Nightspan is a single-player, open-world driving game for Apple silicon Macs, built in Unreal Engine 5.9.
Explore [Port Sable in 2096](docs/design/port-sable.md) across eight districts and nearly 116 km of roads, including two harbor bridges, an underwater crossing and a mountain pass.
Pick one of four original cars or two motorcycles, set a route or just drive.

[Watch all six vehicles in motion](https://racing-project-gamma.vercel.app/) · [Build for Mac](#build-for-mac)

## First drive

Ease left out of the garage onto Ferry Street.
For a skyline view, set a route to Highbank and take the pass up to the old beacon.
Open the city atlas to read the history of each district.
In the garage, use up and down to select a vehicle and left and right to try its seven paint finishes.
Choose Drive to save that vehicle's color, or go back to discard the preview.

| Action | Keyboard and mouse | Controller with Xbox button labels |
| --- | --- | --- |
| Accelerate, brake, steer | W, S, A / D or arrows | RT, LT, left stick |
| Reverse or drive | Stop, hold S and tap R | Stop, hold LT and tap X |
| Handbrake | Space | A |
| Camera, look around, rear view | C, mouse, hold Q | Y, right stick, hold RB |
| Garage | G or 1 to 6 | D-pad up |
| Preview paint in the garage | Left / Right | D-pad left / right |
| City atlas and routes | M or Tab | D-pad right |
| Select and confirm | Arrows, Return | D-pad, A |
| Return to the road after a crash | Hold Backspace for one second | Hold D-pad left for one second |
| Photo mode, capture | P, Return | D-pad down, A |
| Adjust photo distance and field of view | W / S, A / D | Triggers, bumpers |
| Show the last saved photo in Finder | F in photo mode | Y in photo mode |
| Show instruments or switch graphics | H, F6 or pause menu | Pause menu |
| Pause, go back | Esc | Menu or B |

## Build for Mac

The download contains the editable project and its source art.
There is no notarized public installer yet.
The build signs the app locally for your Mac.

Install [Unreal Engine 5.9](https://www.unrealengine.com/download) and full Xcode.
Open Xcode once to finish setup, select it under Settings > Locations > Command Line Tools and install the [Metal Toolchain](https://developer.apple.com/documentation/xcode/downloading-and-installing-additional-xcode-components).
The tested setup for both builds used Unreal Engine 5.9.0 (61469031) and Xcode 27.3 on macOS 26.7.3.

Unzip the download and open Terminal in `racing-project-main`, the folder containing `Nightspan.uproject`.
If you installed Unreal outside `/Users/Shared/Epic Games/UE_5.9`, first run `export UE_ROOT="/path/to/UE_5.9"` with the absolute path to the folder that contains `Engine`.
Build and open the game with one command.

```sh
/bin/bash Tools/Build/mac.sh Development && open Artifacts/Development/Mac/Nightspan.app
```

The build compiles the editor module, authors materials, cooks content and verifies the packaged app.
Run `/bin/bash Tools/Build/mac.sh Shipping` for an optimized app at `Artifacts/Shipping/Mac/Nightspan.app`.
Run `/bin/bash Tools/Build/mac.sh Dmg` to put that app in a verified local disk image at `Artifacts/Nightspan-Mac.dmg`.
The packaged game runs without Xcode or the Unreal Editor.
The tested Shipping app occupied 417 MB and its disk image was 237 MB.
The clean project folder after the build occupied 3.2 GB, excluding Unreal, Xcode and external caches.

## Driving and performance

The simulation advances at 120 Hz, independently of display rate.
Tire grip, weight transfer, suspension travel, motorcycle lean and collisions all use the same [road network](docs/design/roads.md).
High targets 60 FPS on a 48 GB M5 Pro.
Core targets 30 FPS on an 8 GB M3 and keeps the same city, fleet, traffic and handling.
It lowers the rendering resolution, shortens the distance at which the most detailed meshes appear and reduces lighting and reflection costs.
The 8 GB Mac still needs a hardware test.

Run `./Tools/DriveLab/run.sh` with a C++20 compiler for the handling checks and two 63 km simulation drives.
Use [development playback](docs/design/playback.md) to reproduce routes in the packaged game.

[Research](docs/research/) · [Design](docs/design/) · [Art and audio sources](docs/sources/) · [Mac release notes](docs/research/release.md)

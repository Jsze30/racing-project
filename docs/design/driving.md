# Driving Port Sable

Start at rest on the pad of West Quay Garage, looking toward Ferry Street in chase view, the first time in the Kestrel R and later in the player's own vehicle.
Hold the brakes until throttle input and leave guidance off.

## Controls

Read [keyboard and controller input](../research/inputs.md) in the Unreal host and apply driving demands in the 120 Hz simulation.
Use button positions for unfamiliar pads and show the current bindings in Pause.
Keep every action with its standard key in the one table of [NSKeys.cpp](../../Source/Nightspan/Drive/NSKeys.cpp), and take both the input and every hint on screen from there.
Say for each key where it counts: on the road, in menus, in photo mode, in the time menu, on the map or while moving its pin.
The same key may do different things in different places, but never two things in one.
On the Controls page show the bindings for the last device used to drive or navigate.
Keep the active controller's button labels while the player enters a name or room code and after they join.
Ask the engine for the kind of the controller with every press, and name the buttons of a PlayStation controller as printed on it, with the four shapes drawn on key badges and written out in sentences.
Move through menus with the left stick as with the D-pad, but only after it was back in the middle once.
When a chosen key is taken, give the old one to the action that had it, and go on until nothing shares a key.
Leave Escape, Enter, the arrows, the mouse buttons and the D-pad as they are in menus, and refuse a swap that would need one of them.
While driving, an arrow, a number or the right face button keeps its usual job only until an action takes it.
Save only the keys that differ from the standard, and let an action that is new since then give way to them.
The table below lists the standard road controls.

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Steer | A / D or left / right | Left stick X |
| Throttle / service brake | W / S or up / down | Right / left trigger |
| Handbrake or bike rear brake | Shift | Left shoulder |
| Nitro while held | Space | Bottom face |
| Reverse / drive | Hold S / W through a stop | Hold left / right trigger through a stop |
| Repair a car or bike in place | Q | Y / Triangle |
| Cycle chase, cockpit, nose | C | RB / R1 |
| Look around | Mouse movement | Right stick |
| Look back while held | R | Press the left stick |
| Open the garage on its yellow pad | Space | Bottom face |
| Find a garage | G | Click right stick (RS / R3) |
| City atlas or Routes | M or Tab | X / Square for the atlas |
| Time & weather | T | Pause menu or top face in photo mode |
| Phone pairing | P | Pause menu |
| Play together | N | Pause menu |
| Photo mode / capture | O / Space | X / Square in the pause menu, then A / Cross |
| Instruments / graphics preset | H / F6 | Pause menu |
| Previous song, play or pause, next song | Comma, slash, period | D-pad left, up, right |
| Recover and repair after holding 1 s | Backspace | D-pad down |
| Pause | Escape | Menu or right face |

Combine aliases with OR per direction, subtract left from right and cancel opposing keys.
Give a tap a quick response, then build toward four fifths of the available grip and on to full steering if the key stays down.
Carry any time left in the tick into the next range so a slowing car cannot trap a held key at the tap limit.
Let go of it in 20 ms in town and 100 ms on the highway, and return through center before applying opposite lock.
At the default settings in drive, let the keyboard reach full gas in about 43 ms and full brake in 110 ms on cars or 73 ms on bikes.
Release gas in about 29 ms and brakes in 33 ms.
Turn a phone's tilt into a turn rate that stays about the same at any speed, near 11°/s at 10° and 28°/s at 20°, up to what the tires hold.
Past 30° of tilt, wind on to full lock for corners and U-turns.
Turn the way of a transmitter's stick into a share of the turn the car can take, with a cubic part of 0.3 for cars and 0.4 for bikes at every speed, and nothing to ramp or smooth it.
Leave 0.6% around its middle and 1.5% at its ends for a stick that never stops at the very same place.
Put gas and brake on the two halves of the throttle stick, with 5% of each half around the middle, and change to reverse only from 15% of brake.
Keep each of them off after every pause until the stick was in the middle or beyond, because a throttle stick stays where it was left.

The USB [Radiomaster Pocket Joystick](../radiomaster.md#usb) reports 8 axes and 24 buttons.
Apply its [defaults](../../Config/DefaultGameUserSettings.ini) only to `TransmitterRadiomasterPocketJoystick32`.
Steer on CH1 and split CH3 at center for gas above and brake below.
Use CH5 for the handbrake, CH6 for nitro, the upper half of CH7 for the camera and CH8 for repair.
Use CH9 (Switch 1) for recovery and inverted CH10 (Switch 2) for rear view.
Saved layouts take priority.

Keep automatic detection for other devices, including ExpressLRS.
With dedicated driving mixes, take handbrake, nitro and rear view from channels 5, 6 and 7, ignoring centered channels.
The [detected stock Pocket layout](../radiomaster.md#stock-switches) uses channel 9 for the handbrake, 5 for repair, 6 or 8 for nitro and 7 for rear view.
Let every change of a switch start or end nitro and look back, so one that stays pressed in works like one that springs back, and end nitro when the bottle is dry.
Keep a setup from before this standard, except for what its driver never changed.
Read it from the kernel once per frame just before the simulation, and only where the registry marks no keyboard, mouse or trackpad, so macOS has nothing to ask.
Drop its demands after 0.2 s without a report and pause after 1 s, if it is one that repeats its reports.
Rescale dead zones to full travel once, with 8% around the middle and 8% at the ends of a controller's steering, 3% and 4% on its triggers, and 12% and 5% on the stick for looking.
For normal steering, raise the rescaled horizontal stick travel to the power 1.4 and restore its direction.
Above 31 m/s (70 mph) let small movements of either stick and the first tap of a key ask a car for less, down to 45% at 87 m/s (195 mph), and end that by half of the result, so a car that can turn hard stays calm in a straight line.
On an Xbox controller, half stick gives about 38% steering demand and 92% travel gives full demand.
With the handbrake or bike rear brake held, use most of the stick's travel to set the [slide angle](dynamics.md#steering-and-assists).
Near full travel, let the rear swing farther out.
In a car, hold [nitro](../../README.md#nitro) during a slide to pull the path toward the nose while keeping some sideslip.
From 25 m/s up let a car's wheels take a moment for the last 15% of the way back, up to 0.09 s at 80 m/s, because its tail swings over when a thumb lets go at once.
At each press and release of the left stick keep the steering of 75 ms before for the next 83 ms and go on from there, up to a quarter of the way apart, because the thumb tilts the stick as it presses.
Raise each trigger's rescaled travel to the power 1.35 for fine control near the start of the pull.
Compute what a controller's two handles feel once per step from the same crash, scrape, skid and nitro values as the sound, each with a low and a high share.
Start the fine buzz of the tires at a skid of 0.12, where they pass their grip, so a clean road is silent and the hands learn the limit.
Rattle on curbs, grass and gravel, on the side of the wheels that touch them, but not on quays, runways and jump ramps, which are paved.
Let the strongest of the steady ones win, put crashes, landings and curbs on top, and never go beyond 1.
Send zeros in every menu, on pause, before a race starts and while a keyboard, phone or transmitter drives.
Bypass keyboard ramps for analog input and leave road wheel limits and [bike balance](../research/bikes.md) to handling.
On a keyboard or gamepad, hold only the opposite pedal for 175 ms below 0.3 m/s to change direction.
The handbrake blocks this shift.
Require more than 15% brake demand from the trigger to shift into reverse.
Use the [drivetrain reverse limits](dynamics.md) and keep steering relative to the vehicle in both directions.

In drive near a stop, hold gas and brake together for a burnout with W + S or both triggers.
Ignore any overlap caused by the keyboard ramps after a pedal is released.
On fast models, a quick move from rest to full gas on a trigger or transmitter stick can briefly spin the driven tires.
At speed, all of the stick is the [tightest line](dynamics.md#steering-and-assists) the car can hold.

## Jumps

Let cars and bikes roll, pitch and yaw at the same time with the [plane controls](#flying-a-plane).
Show those controls under **In the air** in the pause menu without changing the player's saved road bindings.
Wait for a fresh press of W or S after takeoff to raise or lower the nose.
On a controller, use the left stick for roll and pitch, the bumpers for yaw and Y or Triangle for the camera by default.
Restore the repair and handbrake shortcuts on landing.
Wait for the player to release a held bumper before it can apply the handbrake.

On a [Mode 2 transmitter](../radiomaster.md#mode-2-sticks), roll and pitch with the right stick and yaw with the left.
On a [phone](../../README.md#phone-controller), tilt or slide to roll and press **Nose up** or **Nose down** after takeoff to pitch.
Use Q / E on the keyboard to yaw.

## Flying a plane

Start inside Hangar 3 facing the south door.
Use W to taxi and S to brake, then back up.
Apply each plane's thrust and roll rate consistently across input devices.
Wait for the pilot to release the menu controls before using them as [flight controls](../../README.md#flying).
Hold Space for takeoff power or squeeze the right trigger most of the way while lined up on the runway.
In flight, use Space for full thrust or the trigger for variable thrust.
In normal flight, let the engine return to idle on every plane when the pilot releases the throttle.
Use Shift, the down arrow, the left trigger or the [RadioMaster handbrake switch](../radiomaster.md#take-off-and-brake) to brake.
Hold V, A on Xbox or Cross on PlayStation for the afterburner.
Unless the afterburner is firing, let the airbrake override the throttle and bring the engine down to idle.
Add up to a quarter of normal full thrust only on a hands-off runway approach if the plane gets too slow.
Keep the pilot in charge of thrust with a transmitter, even on approach.
Lowering the gear or holding the brake alone never adds power.

Use A / D or the left stick to steer on the ground and roll in flight.
Use Q / E or the bumpers to steer on the ground and yaw in flight.
In normal flight, keep the plane close to its chosen bank as the nose turns.
In a hover, A / D turn the Harrow and Corona and Q / E slide them sideways.
On a hands-off runway approach, continue the descent through the switch to hover while forward speed stays above taxi speed.
Show the plane's takeoff speed beside the gear indicator.
For a runway takeoff, lift off once the plane reaches takeoff speed and the pilot holds W or pulls the left stick back.
In flight, press W or pull the left stick back to raise the nose, and press S or push forward to lower it.
In steady flight, use a tap for a small correction or hold W or S for about 0.36 s to reach full pitch input.
On release, return from full input to neutral in about 0.17 s.
Switching directly between W and S takes about 0.13 s from full input to center, even while firing.
At flying speed, allow about 0.29 s to reach full input and 0.15 s to return on a controller.
Use the quicker response for high-angle pitch-ups on the keyboard too.
Let a powered climb steepen with speed according to the [plane](../../Source/Nightspan/Drive/NSSkyport.h).
Level out shallow climbs and dives when the pilot releases the pitch control.
Hold a steep bank when the pilot stops rolling.
At 90° lift still turns the plane, but gravity pulls it down.
Let a pilot who keeps pulling under power continue through a loop.

With the gear up and room below, let a fresh hard pull as the pilot cuts thrust raise the nose above a nearly level flight path.
Give the F-22, Wisp, Scythe and Corona more nose travel than the F-35A.
In a near-vertical climb, let the four planes with thrust vectoring, the Extra 330SC and the Jester coast up and slide tail first when the pilot cuts thrust.
Let speed, lift, drag and gravity determine the path through both maneuvers.
Restore normal flight as the nose lines up with the direction of travel.

On a [Mode 2 transmitter](../radiomaster.md#mode-2-sticks), lower the left stick fully for idle, raise it for thrust and move it sideways for yaw.
The right stick controls bank and pitch.
Use the handbrake switch to brake and the nitro switch for the afterburner.
On a [phone](../../README.md#phone-controller), tilt or slide to steer and hold **Gas** for thrust.
**Nose up** and **Nose down** take the places of **Nitro** and **Handbrake**.
**Nose up** also starts the takeoff run.
Use **Brake** to override thrust.

## Steering a boat

At the dock, compare [all 26 boats](../../README.md#boats) under power at 70% of each boat's top speed with the helm hard over.
Show that turn rate in degrees per second as **Cruise turn**.
Reduce steering as the jet loses thrust and let heavy boats coast while the engines reverse.
Raise the bow under acceleration and let it settle as the hull planes.
On a foiler, keep the foils in the water as the hull rises.

## Views

Advance the shared [camera](../research/experience.md) at 120 Hz and interpolate its pose with the chassis without additional engine lag.
In chase, measure from the axle midpoint projected onto the road at static ride height, following chassis translation in the air.
Start the chase view high enough to see over the roof or helmet.
Widen the chase, cockpit and nose views from city speeds through highway speeds, and widen them further on nitro.
As speed builds, lower the chase camera slightly while keeping the same following distance and aim relative to the road.
Leave more room for jumps.
Let the car pull ahead of the camera under acceleration and come closer on the brakes.
Give each full-power upshift a brief extra pull.
Build up roadside blur, dust, wind and tire noise with speed.
Tremble the road in chase and nose view without moving the vehicle in the picture or tilting the horizon.
Keep the vehicle and wheels sharp.
Preserve vertical coverage on wider screens and widen vertically on narrow screens until both rear corners fit with 8% side clearance.
Keep the rear tires in frame and the roof below the horizon, with a clear view of the next stop line on approach.
Blend body yaw toward travel yaw from 3 to 18 m/s forward speed, limiting the shortest signed difference to ±18° and using body yaw in reverse.
Apply critically damped springs `a = ω²(target - value) - 2ωv` to height and unwrapped yaw with ω of 22 and 16 rad/s respectively.
In a drift look along the path and up to 19° into the bend, through a full spin too, and swing behind the car at no more than about 180°/s when it drives off another way.
Keep the rear axle in the middle of the picture, and move on to the middle of the car as it turns from 45° to 135° away from the view.
Keep the horizon level in chase through a motorcycle turn and follow 18% of the lean up to 8° in the cockpit.
Near a lamp post, ease the chase camera to one side and keep that side through an orbit.
Sweep a 0.15 m sphere from the vehicle center at seat height to the desired lens, ignoring the player, whatever covers that center and what just broke off, and stop 0.03 m before contact.
Ease extension over 0.35 s and hide obstructing player meshes if the camera is forced inside the body.
In chase, let every jump that a wall gives the lens run out as a glide, no closer than 0.075 m to anything solid.
When a rider comes off, move on from the wheels of the motorcycle to the rider within 0.4 s, and stay above the water.
Start 47 mm behind each [car's](../research/vehicles.md) eye point with 67° of vertical coverage.
Mount the rearview mirror high on the windshield, or on a low stand in the open Tern R.
Show each side view only in its outside mirror, including on the McLaren F1.
Widen the view on narrow screens and let the driver turn toward either mirror with the mouse or right stick.
If a side impact breaks an outside mirror, stop its view until the car is repaired.
Follow suspension travel as the driver leans forward under braking and sideways in a turn.
Press the driver back and slightly down as nitro pushes the car, then ease back to the usual position.
On motorcycles raise the eye by 60 mm and allow room for the grips as the bike leans.
Keep cockpit and nose view calm while turning.
Follow yaw through a critically damped spring at 14 rad/s that never lags more than 3.5°, and look about two thirds of the way toward the path in a slide.
Pitch with the road and take only a quarter of the suspension pitch, and in the cockpit a quarter of the body roll, until the vehicle tips over.
Mount the nose camera 0.1 m ahead of the bumper and aim it down 2.5°.
Start near eye height and lower it toward 0.66 m as speed builds.
Turn the view by 0.12° per count of the mouse, or by the right stick at up to 225°/s sideways and 135°/s up and down, half of it cubic and with less up and down the more sideways the stick is.
In the cockpit, let the player look 125° to either side in a car, 135° on a bike and 145° in a plane.
At the helm, allow a full 360° turn and use the same up and down controls as in the cockpit.
In all seated views, start to recenter after 2.5 s at rest or 0.6 s at speed and stop as soon as the player looks around again.
In cars, on bikes and in planes, allow a full turn in chase and limit nose view to 100° either side and 35° up or down.
In chase, wait 0.6 s after stick input or 1.5 s after mouse input and ease back over 0.8 s.
On the road, hold rear view to look back from ahead of the vehicle and release to return to the selected view.

In a plane, look straight ahead from the pilot's seat and follow the full pitch and bank of the airframe.
Keep the viewing angle fixed relative to the cockpit unless the pilot looks around.
Steady the nose camera toward the flight path.
Widen the view as speed builds near the runway and let the afterburner widen the cockpit and nose views even at altitude.
On a boat, widen the view with speed over the water even in a slide and bring the chase camera down toward the wake.
Keep the helm camera with the wheel, soften pitch and roll over waves and leave out the extra vibration from speed and nitro.
Switch views immediately during a plane or boat countdown.

Open a race or Chase with a 1.8 s shot back along the start line, then swing from the front of the vehicle to chase over 2 s before the countdown.
At the finish, run time at 30% for 0.35 s and ease back to normal by 1.25 s while the vehicle rolls to a stop.
Swing to the front three quarters on the side with more open pavement and bring in the results 2.8 s after the line.
After a catch in a Chase against the computer, swing instead until the other vehicle stands 17° beside the player's own, from the side with more room, and let both lie where they came to rest until the player restarts or leaves.
Set type on the world only on a solid slanted plate: yellow for a win, dark for a loss, white for an announcement and mint for GO.
The result sweeps in on such a band, which then narrows into the head of the results.
After a touch in a Chase, hold the band and its shade back for 0.85 s and set it above the two vehicles, so the impact shows.
In chase, fade a car behind the player from 2 m to 1 m off the lens, down to 45% and in all its parts alike.
Hide any vehicle that reaches the lens.

## Instruments

Draw the canvas HUD after upscaling inside the intersection of the platform safe area and a 5% inset on each edge.
Use segmented figures for speed and [Barlow Semi Condensed SemiBold](../sources/type.md) for labels.
Show whole mph from ground speed and the engaged gear, D for single speed or R for reverse, at lower right in chase and nose.
Drive cockpit gauges from the same values and offer the digital overlay when the cluster is hard to read.
Keep directions at upper left, wrapping the district below the arrow and distance on narrow screens.
In **Chase**, start directions at **GO** and update the hunter's mini-map route as the runner moves.
Show the next turn, the road distance to it and the street name when known.
Put the straight-line distance and direction on a separate tag labeled **Rival** in solo play or with the runner's name in a room.
Keep the tag at the screen edge when the runner is out of view, even without a road route.
In **Escape**, give every hunter the arrow, name and distance that friends have, even with instruments hidden, and fill the tag red when that hunter is less than about 2 s behind.
Count the distance to the rival in steps of 10 ft from afar, so a gap that closes by a few feet a second is seen to close.
Toggle the map, speed and turn prompts together with H or the Instruments option in Pause.

## Choosing and recovering a vehicle

Freeze the shared clock, traffic, signals and driving input in all menus and photo mode, using real time only for UI and camera controls.
In a room with friends the city keeps moving behind every menu, because it belongs to everyone.
Use WASD, arrows or the D-pad to navigate menus, Space or bottom face to accept and Escape or right face to cancel.
On the road, open the [garage](../../README.md#garage) at rest on one of the nine yellow `GaragePads`.
Six are inside `Garages`, one is at the West Quay starting point, one is at Hangar 3 and one is at West Quay Dock.
Away from a pad, G or a right stick click opens the atlas at the nearest garage, hangar or dock.

Keep the seven road garages limited to cars and bikes, including Skyport Garage on Airfield Road.
Offer **Planes** only at Hangar 3 and **Boats** only at West Quay Dock, alone and in a room.
Open the garage on the vehicle the player arrived in.
From a car or bike, press **F** for **Planes** at the hangar or **Boats** at the dock.
On a controller, cycle to that tab with **X** on Xbox or **Square** on PlayStation.
Once there, use **1** through **9** to select one of the first nine planes or boats.
Treat a plane as parked when grounded in Hangar 3 or on its pad at up to 3 m/s with no crash in progress.
Treat a boat as parked in its berth at the dock at up to 3 m/s.
Press G, click the right stick or choose **Garage** in the pause menu to open the garage when parked.
Elsewhere, the same controls show the aircraft's hangar or the boat's dock on the atlas.
Closing the atlas returns to the previous screen, while traveling to its own pad puts the plane or boat back there and traveling anywhere else puts the player in their road vehicle.
Keep the plane or boat, livery, view and route on **Back**.
At rest in the hangar, on the plane's pad or in the boat's berth, tap Space, A or Cross to open the garage.
In free drive, hold Backspace or D-pad down for one second to return the plane to the runway with its current livery.
Use the same recovery after a crash.
The same input puts a boat back in clear water where it last was.
Offer **Leave plane** or **Leave boat** in the pause menu only when parked on the pad.

Use W / S to browse, Q / E to preview paint and A / D to change class for cars and bikes.
Class D holds the six everyday cars.
Switching to bikes from D lands on C and switching straight back restores the selected car and finish.
Number keys 1 through 9 select a road vehicle directly.
For a car or bike, click a paint swatch to preview it, then choose **Drive**.
Cancel or reselect the current vehicle to keep its damage and nitro.
On a change, place the new vehicle at rest in drive on the same pad.
Keep that vehicle and its finish as the player's own, also between sessions.
A race or a Chase takes its vehicle and paint from its own setup and gives the player's own back at the end, however it ends.
Paint the opponent in a Chase in one of the two finishes that lie farthest from the player's in lightness and hue, and count the number on every further car's plate up.
During an event the pads are off.
Keep the lens of the garage screen on an oval inside the open floor of the room and below its ceiling, and widen its view to frame the vehicle from there.
Show the abilities of the selected vehicle in the same strip as the setup of a race, and frame the vehicle above it on both screens.
Cancel a reset hold on release or entry to a menu.
Recovery looks for a clear lane on the current road, then a connecting road on the same deck, with West Quay Garage as the fallback.
It clears dents, scrapes, wheel damage and power loss.
In a race or Chase a vehicle is either as new or wrecked, by the one rule and the times in `Wreck` of [NSVehicle.h](../../Source/Nightspan/Drive/NSVehicle.h), the same for the player, friends and computer drivers.
Measure a crash by the speed it takes, not by the speed driven, and leave out scrapes and whatever breaks loose.
Show the player's own wreck slower than it happens from a recording, to its end even when the time runs out meanwhile, and never slow the race down for it.
Look at it from where nothing stands between, and go round a gate, pole or car before it fills the picture.
Put the vehicle back a little before the crash, never past a gate or ahead, and let it flash until it stands clear of every other one.
Use Repair vehicle in free drive to clear the same damage without changing position or speed.
A race or Chase has no repair for cars and motorcycles: no setting, no effect of the input, and no button or hint.

Start a separate 10-second countdown for each vehicle when it catches fire and clear it if the fire goes out.
Show **Vehicle fire**, then the time left with instruments on.
At zero, show **Vehicle exploded** and let the blast ignite exposed vehicles within 9 m and at most 3 m above or below it.
Respect damage protection and never restart an existing fire or explode the same wreck twice.
Let a successful repair put out the fire before the blast or restore engine power afterward.
Pausing solo stops the countdown, but opening a menu in a live room lets it run.

Flush held menu actions before returning to driving and discard paused time from the simulation accumulator.
Gas, brake and steering are the exception: whoever holds them while a menu closes drives on at once.
On focus loss or active pad disconnect, pause and require neutral controls before returning to the road.

## Computer drivers

A level is a share of the best time that the player's own vehicle can do on that course, solved anew for each race from handling, weather and course, so a change to the physics needs no new numbers.
Before a race let the car drive itself round an empty pad and read its real grip, brakes and pull from there (`limitsOf`), as `cornerLimit` and its kin are only estimates.
No computer driver may use more than that at any level, neither in a race nor in a Chase.
Raise a level by better driving: later brakes, a better line, nitro where it gains the most, a turn thought over in time.
Take a cheap way to win away by better driving or a fair rule, never by extra speed or grip.
Judge the levels with players who drive through `Controls` and the full physics from the normal starting grid.
In solo events, start the player sixth on courses under 3 km where more than three quarters of the road is narrow, and ninth elsewhere.
Use the same start for a timed run without rivals and keep each recorded ghost at its original start.
Keep earlier car records readable and their ghosts selectable while tracking new car times separately.
Retain existing bike and boat results.
When the player chooses D, fill the field with everyday cars at their own power levels and vary the colors of repeated models.
Let friends choose different classes in a room unless the host requires the same vehicle.
Jump races need a C to S vehicle to clear the launch gap.
Keep the shared grid for a room event.

## Friends

Friends fill the same slots as race rivals, so they share their models, engine voices, map marks and results.
Give each seat in the room one color and one name, and use them in every list, tag and mark.
`Room::name` has the name a friend typed, or Player 1 to Player 8.
Keep only characters that all three typefaces have, at most twelve, and cut a name again when it arrives from another Mac.
Spell a name on a controller like in an arcade, the last letter up and down, one more to the right and one less to the left.
Say that somebody has joined only once their name is there.
With **Start solo**, begin a race or Chase in a room with the same opponents, street traffic, ghost and records as when playing alone.
With **Invite & wait**, start only if at least one invited friend joins.
In a Chase with friends, list both sides in the setup and let the organizer move anyone, but always keep somebody on each.
Give everyone an arrow to each driver on the other side.
Friends keep the full abilities of the vehicle they picked, or all get the organizer's.
With **Rivals** set to **Friends only**, a race keeps its own **Traffic** setting and has no computer racers.
The event becomes shared when the first friend joins.
From then on keep no records.
Set computer rivals to the performance of the quickest player on the original grid.
When friends join a solo race, keep the original driver's vehicle performance.
Share that vehicle and the wetness at the start with every Mac, and calculate target times in the original grid order even if a friend took a rival's place.
That keeps the remaining rivals at the same pace if another Mac takes over.
On a crest press a motorcycle among them down as the air presses the cars, or it takes off at their speed.
Among motorcycles alone hold the rear tire exactly at its limit, or the strongest engine swings the tail round in every bend.
Keep the street cars for free drive, the shared event and the host's solo race separate, even where the same roads overlap.
Leave each group's cars in place when another driver joins or leaves.
Identify the event in street car updates, views and damage so a late packet cannot put a car in a different event.
When friends start another event while the host is still on the results screen, keep the old cars only with those results.
When a friend replaces a computer racer, pick the last one on the grid before GO or the last one behind the player on the road.
Show an invitation only to the friends who are asked, with who asks and what for.
Never pull anybody into an event who hasn't accepted.
While others race, keep what each friend wants to start next and give everyone their turn.
Whoever calls friends to something else gives up their first call.
Let them pick a vehicle and a color first, while the event and whatever they are in themselves go on.
A race can begin while any page is open, so what the player types, picks or waits for there goes with the page.
When a friend joins a shared Chase already in progress, put them on the hunting side even if a runner once held that seat.
Keep the runners and the catches separate so later arrivals know whom to pursue and can read the final result.
Use the host's count or the last runner's name at the finish, even if someone leaves while the result is on its way.
Use numbered `Room::plain` labels on the paired phone and keep player names on the Mac.
Float the name above the roof and no lower than the point where the road ahead vanishes, fading it out from 80 to 170 m.
Dim the mark of a friend with a menu open.

In multiplayer free drive, show **Quick TP to Friend** below **Resume** in the pause menu and above the districts in the atlas and Routes.
Use the menu's confirm button in Pause and the teleport button on the map.
Go straight to the only available friend or show a list when there are several.
Show why a friend is unavailable and skip them when navigating the list.
Check availability again and leave the player in place if there's no safe spot nearby.

The [room screen](../../Source/Nightspan/Drive/NSRaceMenu.cpp) shows a connection as Weak above 200 ms and as Reconnecting while nothing arrives.
Leave out of its codes the characters that are easily misread, both on the keyboard and in the controller's grid.
The [Mac bridge](../../Source/Nightspan/Host/NSRoomBridge.cpp) only moves messages, and the game checks everything a friend sends.

## Photo mode

Save the driving view and orbit the frozen vehicle around its center using mouse or right stick, with pitch from -15° to 80° above horizontal.
Dolly in and out with W / S or right / left trigger at 4 m/s from 0.5 to 15 m beyond the body surface.
Narrow or widen vertical field of view with A / D or left / right shoulder at 30°/s between 25° and 80°.
Press Space or bottom face to save a clean PNG without instruments in `Saved/Screenshots`.
Press F, X or Square in photo mode to show this session's last photo in Finder.
Report write failures in the menu and restore the saved view on cancel without advancing the clock.

## Finding a road

Frame Crown's twin peaks from the island return, Kiln's cranes across the low span and Highbank's beacon above the north tunnel portals.
Follow the [high bridge boards](signage.md) eastbound, with a [3 m arrow](../research/streets.md#paint-and-exit-signs) over the Kiln through lanes and another over the Breakwater exit toward Seawall.
Open the [City atlas](../../README.md#city-atlas) with M, X on Xbox or Square on PlayStation.
Tab opens Routes from the road.
Move the pin with WASD, the left stick or the D-pad, or drag it with the mouse.
Press Tab or click the left stick to browse the ten district waypoints with W / S or D-pad up / down.
The pin moves freely from the first moment, and a dot marks the lane it will use.
Drag anywhere else to pan.
Zoom changes only when the driver asks for it.
Zoom with the wheel, minus and plus, or LT and RT.
Point at the map to preview the lane and street a click will pin.
Press E or pull the right stick down to pin the center of the map.
Click the right stick or press Home to fit the city.
Custom pins snap to a clear lane with wheel support and space for the vehicle.
In the atlas and Routes, Y or Triangle selects and centers the road garage nearest the vehicle.
Pressing it again keeps the same garage selected.
Press G to select the nearest garage, dock or hangar and press it again to cycle through them.
Press F, X on Xbox or Square on PlayStation for directions.
Press Space, A or Cross to travel to the selection, or Escape, B or Circle to close the map.
Mark Hangar 3 with a cyan airplane, separate from the house at Skyport Garage, and West Quay Dock with a cyan boat.
Route to the street outside the hangar, or from the end of Ferry Street over the open quay to the dock, and place the player on the yellow pad when they travel there by car or bike.
Press X on the keyboard, LB on Xbox or L1 on PlayStation to end guidance.

[Routing](../../Source/Nightspan/Drive/NSRoute.cpp) uses A* over directed roads, accounting for speed limits, approach direction, turns and signals.
Match by supported deck, heading and continuity from the previous lane, retaining the last match while airborne.
Show one Phosphor turn arrow, remaining lane distance and the signed district at least six seconds before the last legal lane change, or immediately for nearer turns.
After a missed turn, recompute from the committed outgoing lane.
At the destination, clear the route and briefly show the arrival notice when instruments are on.
Leave every road available without checkpoints, timers, scores or completion prompts.

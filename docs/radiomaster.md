# RadioMaster Pocket ELRS in The Racing Project

Keep all aircraft and receivers powered off.
Use a simulator-only model and never bind it to an aircraft.

## Copy the stock layout

1. On the [Pocket](https://cdn.shopify.com/s/files/1/0701/8066/7584/files/Pocket_A1.8.pdf?v=1770617495), press **MDL**, highlight **POCKET** or **FPV DRONE**, press the wheel and choose [Copy Model](https://manual.edgetx.org/bw-radios/model-select).
2. Confirm an empty slot and choose **Select Model** on the copy.
3. Press **PAGE>** for **Setup**, name the copy **TRP** and disable **External RF**.

### USB

Disable **Internal RF** and select [USB Joystick > Classic](https://manual.edgetx.org/bw-radios/model-select/setup#usb-joystick) if available.
Connect the top USB-C port with a data cable and choose **USB Joystick (HID)**.

Check the device name in **Pause > Controls > Transmitter**.
These defaults apply to **Radiomaster Pocket Joystick** over USB with 8 axes and 24 buttons.
Saved assignments take priority.
Your radio's mixes determine which physical switch sends each channel.

| Channel | Action |
| --- | --- |
| CH1 | Steer |
| CH3 | Gas above center, brake and reverse below center |
| CH5 | Handbrake |
| CH6 | Toggle nitro |
| CH7, upper half | Change camera |
| CH8 | Repair |
| CH9 (Switch 1) | Hold for one second to recover |
| CH10 (Switch 2, inverted) | Rear view |

### Bluetooth

Set **Internal RF** to **CRSF**.
From home, choose **SYS > Tools > ExpressLRS >** [BLE Joystick](https://www.expresslrs.org/quick-start/transmitters/lua-howto/#ble-joystick-esp32-txes-only).
On the Mac, open **System Settings > Bluetooth** and connect **ExpressLRS Joystick** or **ELRS Joystick**.

### If Bluetooth feels slow

In **Pause > Controls > Transmitter**, move a stick and compare the raw dots with the calibrated bars below.
If only the bars lag, run **Set up**.
USB and Bluetooth can appear as different products, each with its own calibration.
If the dots lag too, use [USB](#usb) for the least delay.
Try **High** with **F6** if your Mac can sustain 60 FPS.

On a 2.4 GHz Pocket with ELRS 3.3 or later, use only the **TRP** model with its own receiver number and all receivers off.
Check **SYS > Tools > ExpressLRS >** [Packet Rate](https://www.expresslrs.org/quick-start/transmitters/lua-howto/#packet-rate-and-telemetry-ratio).
If it's below 250 Hz, try **250Hz** (skip **D250**) and save before starting **BLE Joystick**.
Keep a stable 250 or 500 Hz setting.
The [radio's update rate](https://github.com/ExpressLRS/ExpressLRS/pull/2050) and the Mac's Bluetooth timing are separate.

## Stock switches

With the [USB defaults](#usb), CH9 is **Recover** and you can skip to [Mode 2 sticks](#mode-2-sticks).

On other Pocket and ExpressLRS profiles, the game detects the **POCKET** or **FPV DRONE** switches if CH9 is a joystick button.
Press and release **SE** once after connecting so the game recognizes the stock layout.
Hold **SE** (CH9) for the handbrake.
Flip the top-left **SA** (CH5) either way to repair a car or bike in free drive.
Press **SD** (CH6 or CH8) to toggle nitro.
Flip the switch on CH7 to look back and flip it again to look ahead.
**SA** controls rear view only with the [dedicated mixes](#optional-dedicated-mixes), which put it on CH7.

If **SE** fails, check CH9 on the radio and **Switch 1** in **Pause > Controls > Transmitter**.
Saved assignments override detection, even if you change models on the radio.
To restore the stock switches, select **Handbrake** and press **SE**, then assign **Repair** to **SA** and **Nitro** to **SD**.

## Mode 2 sticks

Check **AETR** order on the radio’s channel monitor.

| Channel | Source | Stick | Road | Plane | Boat |
| --- | --- | --- | --- | --- | --- |
| CH1 | Ail | Right sideways | Steer or roll in the air | Steer or bank into a turn | Steer |
| CH2 | Ele | Right forward/back | Lean on bikes or pitch down/up in the air | Pitch down/up | Bow down/up in the air |
| CH3 | Thr | Left up/down | Gas/brake, hold down to reverse | Taxi speed on the ground, thrust in the air, idle at the bottom | Ahead/brake, hold down to go astern |
| CH4 | Rud | Left sideways | Yaw left/right in the air | Yaw left/right | |

Cars and bikes use CH1, CH2 and CH4 for jumps even if you assigned them to other road controls.
If you hold a remapped pedal through takeoff, return the stick to center before using it to turn in the air.

On the road and in a boat, center CH3 by hand before driving and after each pause.
On fast models, moving CH3 quickly from center to full gas at a stop can make the tires chirp.
Leave CH2 free of other assignments in the game so it can control bike lean and a boat's bow.

## Drones and helicopters

Center the left stick before takeoff.
Raise it to climb and lower it to descend.
The center band holds height.
Use the left stick sideways for yaw and the right stick for forward, backward and sideways flight.
Hold the **Handbrake** switch to fire on a drone or helicopter.
On a drone, toggle **Nitro** on for stunts and push the right stick past two thirds of its travel.
Left or right rolls the drone, forward or back flips it.
Center the right stick between tricks and toggle **Nitro** off to fly normally.

For a matching response across devices, start with linear outputs and 100% weight in [EdgeTX Inputs](https://manual.edgetx.org/bw-radios/model-select/inputs-mixes-and-outputs/inputs).
The game applies one [Actual Rates](https://github.com/betaflight/betaflight/blob/4.5.2/src/main/fc/rc.c#L192-L201) curve to each axis after the device dead zone.
Pitch and roll use 30% center sensitivity and 12% expo, yaw uses 19% and 26%, and climb uses 50% and 15%.
These are game settings for self-leveling flight.
Adding expo on the radio softens the center a second time.

## Take off and brake

Choose a plane at [Hangar 3](../README.md#flying).
The game reserves CH1 through CH4 for flight without changing your road assignments.
You start inside the hangar, facing its south door.
Lower the left stick fully to take control, then raise it a little to roll out like a car, steering with the right stick.
On the ground, the position of CH3 sets the taxi speed.
Turn right onto the runway and raise the left stick past the middle for takeoff power.
From then on, the position of CH3 sets thrust.
Keep the left stick up and pull back on the **right stick** at takeoff speed to lift off.
Keep pulling to climb and center the stick to level out.
Push forward to lower the nose.
To land, line up with a runway, lower the left stick and center the right one when you see **Let go to land**.
In the **Harrow** and **Corona**, pull back on the right stick to lift off vertically and raise the left stick to fly ahead.

Hold the **Handbrake** switch to override thrust and apply the wheel brakes on the ground or the airbrake in flight.
Held at a standstill, it backs the plane up.
Toggle **Nitro** for the afterburner.
If you remapped **Handbrake**, use its switch on CH5 or higher.
If you have no brake switch, hold the **Down arrow** on the keyboard.
Lower the left stick before releasing the brake if you want to stay at idle.

## Drive a boat

Choose a boat at [West Quay Dock](../README.md#boats).
Boats use your road assignments.
Raise the left stick to go ahead and lower it to brake, then go astern.
Steer with the right stick.
Hold the **Handbrake** switch to let the stern slide and toggle **Nitro** for a push.

## Optional dedicated mixes

Skip these mixes to keep the [USB defaults](#usb) for camera, recovery and rear view.

1. With **TRP** selected, press **MDL**, then **PAGE>** to [Mixes](https://manual.edgetx.org/bw-radios/model-select/inputs-mixes-and-outputs/mixes).
2. Press the wheel on an empty channel or hold it for **Edit**.
3. Use the stick sources above for CH1 through CH4.
   Set CH5 to **SE**, CH6 to **SD**, CH7 to **SA** and CH8 to **SB**.
4. Use one mix per channel with **Weight** at +100% and **Offset** at 0.
   Leave **Switch** blank, even for switch sources.
5. Remove the CH9 mix so **SE** sends only CH5.

Center **SB** before connecting and open **Pause > Controls > Transmitter**.
Follow these steps even if you already moved **SB** and it triggered nitro.

1. Select **Repair**, move **SB** to one end and wait for **Axis 8**.
   Return it to center between repairs.
2. Select **Nitro** and press **SD** to bind CH6.
   This restores nitro if CH8 took its place.
3. Select **Handbrake** and press **SE** to bind CH5.
4. Check that **SA** moves the **Rear view** bar.
   If needed, select **Rear view** and flip **SA**.

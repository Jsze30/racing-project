# Port Sable sound effects

The 49 files in [DriveAudio](../../Content/DriveAudio/) are game effects made for The Racing Project with OpenAI Sound.
The mix contains no music.
Each file is mono, 48 kHz, signed 16-bit PCM.
The original stereo takes and continuation data are private production files.

- The race and chase countdowns play three [Grid](../../Content/DriveAudio/Grid.wav) tones followed by [Go](../../Content/DriveAudio/Go.wav).
- The engine mix blends idle, low exhaust, intake and loaded engine recordings.
  The V8, V10, V12 and six-cylinder cars use different mixes, with a low exhaust layer that carries through the gear changes.
  [Growl](../../Content/DriveAudio/Growl.wav) adds the low exhaust note under load and [Headers](../../Content/DriveAudio/Headers.wav) adds the V8 exhaust pulses.
  The Kite and Brontide use separate four-cylinder and twin recordings.
  Shifts, throttle lifts and turbo pressure changes trigger short recordings over the continuous engine sound.
- The electric vehicles blend motor whine and reduction gears at different levels and playback rates.
  [Field](../../Content/DriveAudio/Field.wav) follows the electric drive's torque and speed.
  The Alba emphasizes the gears, the Halcyon emphasizes the motor and the Wraith adds a retimed belt recording.
  The Meridian and Marlin add a straight-cut gear recording, and the induction sound follows the load on the electric drive.
  A separate recording follows the regenerative force delivered through the wheels, including on the hybrid Vesper.
- Tires use road spray, with a separate sustained squeal when traction breaks.
  A hard suspension compression makes a distinct thump.
  The change in speed at the contact selects a tap, chassis thud, crunch or heavy wreck.
  Glass, metal scrapes, collapsing poles, hydrant jets, tire damage and fire have independent sounds.
- The wind rises on open spans and is louder for riders.
  Tire and wind pitch keep rising through the Vesper's top speed, even when the driver holds the same gear.
  Passing vehicles share one recording of a motor and tires on wet pavement.
  Its position, pitch and volume follow each car.
- [Rain.wav](../../Content/DriveAudio/Rain.wav) was generated with the OpenAI Sound plugin (`audiogen`), looped with a 0.8-second crossfade and converted to 48 kHz mono.
  The loop grows louder as rain intensifies and fades out in tunnels.
- A harbor recording fades in near the water and recedes inside the tunnels.
  The engine and tire sounds pick up a short reverb as the vehicle passes the tunnel entrance.

The other looping samples use a head-to-tail crossfade with the seam moved to the middle of the take.
The runtime changes pitch, level and filtering using engine load, shaft speed, tire slip, road type and camera position.

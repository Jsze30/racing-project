# Port Sable sound effects

The 17 files in [DriveAudio](../../Content/DriveAudio/) are game effects made for Nightspan with OpenAI Sound.
The mix contains no music.
Each file is mono, 48 kHz, signed 16-bit PCM.
The original stereo takes and continuation data are private production files.

- The idle layer is an isolated car engine at rest.
  The Kestrel combines an edited idle recording and retimed, filtered high-rev engine audio.
  The Vesper and Kite use a combustion engine and a motorcycle engine respectively.
  The gearbox clicks when torque returns after a shift.
- The electric vehicles blend motor whine and reduction gears at different levels and playback rates.
  The Alba emphasizes the gears, the Halcyon emphasizes the motor and the Wraith adds a retimed belt recording.
  A separate recording follows the regenerative force delivered through the wheels, including on the hybrid Vesper.
- Tires use road spray, with a separate sustained squeal when traction breaks.
  A hard suspension compression makes a distinct thump.
  The impact sample plays on a collision.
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

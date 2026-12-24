# Port Sable sound effects

The nine files in [DriveAudio](../../Content/DriveAudio/) are game effects made for Nightspan with OpenAI Sound.
The mix contains no music.
Each file is mono, 48 kHz, signed 16-bit PCM.
The original stereo takes and continuation data are private production files.

- The idle layer is an isolated car engine at rest.
  The Kestrel combines an edited idle recording and retimed, filtered high-rev engine audio.
  The Vesper and Kite use a combustion engine and a motorcycle engine respectively.
  The Alba, Halcyon and Wraith share an electric motor layer with different playback rates.
- Tires use road spray, with a separate sustained squeal when traction breaks.
  A single impact plays on contact.
- A harbor recording fades in near the water and recedes inside the tunnels.

Each looping sample uses a head-to-tail crossfade with its seam moved to the middle of the take.
The runtime changes pitch, level and filtering using engine load, shaft speed, tire slip, road type and camera position.

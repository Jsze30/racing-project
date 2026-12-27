# Water

## One sea

`Sea` in `NSSea.cpp` is the only owner of the surface.
Physics asks it for height, slope and speed with `at()`, and the material repeats the same sum on the GPU, so a hull sits where the picture shows the water.
Eight waves without a common measure run in from the open sea, and each carries a second harmonic that sharpens its crest.
Their phase comes from the clock of the drive in double precision, so a replay and every frame rate see the same sea.
A chart of 512 x 512 points at 16 m holds the distance to the shore and how far the swell can run up to each place.
It keeps the harbor and the quays calm and the open bay lively.
Cloud and rain raise the waves slowly toward a storm.

A patch of 320 x 320 points at 0.5 m follows whoever steers a boat.
It solves the wave equation at 60 Hz and carries the wakes and the rings of splashes, which boats feel and jump.
Its waves run at 5 m/s, and a hull at that very speed presses less, because it would pile the water up without end.
Rows without a ripple rest, and the whole patch rests 30 s after the last stir.
Lakes and pools keep their flat water.

## The sheet

One mesh around the eye, fine close by and coarse to the horizon, moves along in steps of 8 m.
`M_NS_Sea` lifts it up to 235 m away and only bends its normals further out.
Tiles leave their own flat sea out while the sheet is there, and without the material the sheet shows the old flat water.
Waves smaller than a pixel turn into roughness, which keeps reflections from sparkling.
Ripples drift slowly, because temporal anti-aliasing smears whatever moves without a motion vector.
At night the mirrored ray marches through the chart to the next shore and picks up the lamps there, so the city lies on the water also where screen space reflections end.

## White water

`NSWake.cpp` draws spray, rooster tails, wash and the long trail from the marks that a hull leaves sixteen times a second.
Nothing is stored per drop: where a drop is follows from the moment it left the hull.
Spray takes 58 percent of the boat's speed along, or it would all fly behind the camera.
It thins out in front of the boat so that the driver always sees her.
Most of it is small, soft and gone within about half a second, and only a few larger clumps hang together close to the hull.
Drops pass most of the light on, so spray gets brighter toward the sun.
Along the rim of a wake the foam is drawn out into streaks, and thin foam melts into the water without an edge.
Foam on the sheet comes from the patch, foam beyond its rim from ribbons that lie on the waves.
Ferries and bridge piers draw the same ribbons in `NSMotion.cpp`.

## Cost

Measured on an M-series Mac at 1920 x 1080 with a boat at speed at night, against the old flat water.
High pays about 0.6 to 1 ms of GPU time, most of it in the base pass, and Core 0.1 to 0.2 ms.
On the CPU, a 120 Hz step of the patch takes about 0.16 ms, one question to `at()` 60 to 70 ns, and drawing the white water about 0.15 ms per picture.

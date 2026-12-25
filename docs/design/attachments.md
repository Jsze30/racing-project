# Player vehicle attachments

Use body coordinates in meters from the [axle midpoint](integration.md#consistent-coordinates).
Mirror positive Y across the centerline unless marked single.
The body owns all running lamps, the car headlights, surrounds and unlit brake and reverse lenses.
Use red running lights at glow 3 and smoked lenses for the switched segments.
The moving mesh lights the same faces at glow 2.4 after dark and 16 under braking, and adds white faces in reverse.
Keep the lens plane clear of surrounding bodywork.
Each segment below runs between two face centers at constant X with full width measured perpendicular to its centerline in YZ.

| Model | Rear face X | Running signature (Y,Z) | Brake (Y,Z) | Reverse (Y,Z) |
| --- | --- | --- | --- | --- |
| Kestrel | -2.290 | (.455,.695) to (.860,.695) | (.455,.634) to (.860,.634), .032 | (.306,.634) to (.401,.634), .026 |
| Alba | -2.420 | Arch from (0,.854) to (.865,.773) | (.525,.719) to (.843,.719), .033 | (.365,.719) to (.472,.719), .025 |
| Vesper | -2.176 | (.896,.470) to (.755,.755) | (.826,.470) to (.685,.755), .032 | (.508,.485) to (.608,.485), .025 |
| Halcyon | -2.245 | Bracket from (.702,.758) through (.844,.758) and (.844,.464) to (.702,.464) | (.778,.515) to (.778,.707), .040 | (.670,.515) to (.670,.601), .026 |
| Kite | -1.039 | (.018,.902) to (.092,.965) | (.014,.871) to (.089,.934), .021 | None |
| Wraith | -1.065 | (.101,.740) to (.101,.850) | Single (-.066,.773) to (.066,.773), .026 | None |

For Kite, leave the tail hollow above the red strokes.
For Wraith, bridge only the brake segment under the seat between the spars.
The moving mesh also owns the lit bike headlamp faces, with the same segment convention and fixed sockets on the fairing.

| Model | Front face X | Color | Segment (Y,Z) | Width |
| --- | --- | --- | --- | --- |
| Kite | .884 | White | (.064,.773) to (.164,.822) | .031 |
| Wraith | .935 | White | Single (-.052,.783) to (.052,.783) | .040 |
| Wraith | .935 | Cyan | (.084,.747) to (.106,.827) | .019 |

## Aero cutouts

The moving mesh owns the blades, hinges and actuators.
Leave a flat dark tray 45 mm below the top of each opening and allow a 4 mm perimeter gap around the following stowed envelopes.

- Vesper has a 1.320 wide wing from X -2.145 to -1.780, centered at Y 0 with top Z .820.
  Its leading hinge at X -1.780, Z .805 lifts the trailing edge 55 degrees.
- Halcyon has two .650 long fins from X -2.130 to -1.480, spanning absolute Y .630 to .900 with top Z .844.
  The inner hinges at absolute Y .630, Z .830 lift the outboard edges 65 degrees.

## Brake hardware

Wheels own the rotating discs and spokes.
The moving mesh fits calipers to the unspun wheel frame.
Use these disc radii and lateral centers relative to the hub, with positive offsets toward the visible wheel face.

| Wheel | Disc radius | Offset |
| --- | --- | --- |
| Cars | .56 times tire radius | .030 outboard |
| Kite front | .155 | Both sides at .052 |
| Kite rear | .115 | .066 right |
| Wraith | .62 times tire radius | .056 left front, .067 right rear |

Keep car spokes clear to .070 outboard over the disc and leave .025 radial clearance beyond its edge.

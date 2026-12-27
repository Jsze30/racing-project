# Port Sable building kits

## Day-one views

Build all eight landmark silhouettes before filling ordinary lots, using the [district centers](README.md) and [shoreline](../research/geography.md) to choose their sites.
At the West Quay garage threshold, leave the bridge deck and first pylon visible through a gap between the terminal and parking decks.
On the eastbound climb, separate Breakwater's radar from Kiln's cranes against the sky and keep the island exit board in front of dark water or wall.
Frame Crown's two tips northwest from the westbound crossing and south from the western tunnel exit, then hide them along Lantern's narrow market street.
Finish street detail first at the garage, ferry turn, market corner and first signal after each tunnel exit, including walls level with elevated lanes.
Reserve the [road sight lines](../research/city.md) before placing lots, including 61 m at 30 mph and 174 m at 60 mph on level ground, extending for wet braking and descents.
Check the lowest car and leaning bike views with signs, bloom and reflections off, then restore signs and move any facade light that competes with a signal.

## Lots and podiums

Derive lots once from the shared road geometry in meters, excluding sidewalks, abutments, ramp sweeps, portal cuts and the sight lines above.
In the [scene library](README.md), seed massing, tenants and occupancy separately by city seed, generator revision, stable block and lot IDs.
Emit shell geometry and instance transforms through the shared chunk builder, using [Unreal authoring](../research/authoring.md) for reusable bays and materials.
Reserve corners, lobby and loading doors before fitting [3 m bays](../research/architecture.md), absorbing remainders in solid end walls and using frontage under 6 m for service courts.
Share slab edges, cores, doors, vents and blank bays across districts, but keep each landmark assembly unique and never repeat the same height, frontage and roof combination on adjacent lots.
Start a Crown podium on a 72 by 54 m footprint with a 24 by 18 m open court, a 6 m lobby level and two 4.5 m floors above.
Run 9 m column lines through the podium, step the tower back at least 6 m and carry its core to grade beside the court.
Where tower columns miss the grid, show a deep transfer beam above the lobby and land both ends on piers.
Cut a 6 m rear loading bay through the outer wall only, with a recessed shutter, dock bumpers and a service route to the core.
Return storefronts around exposed corners, recess entries 0.9 m and bolt canopy rods into the slab edge above the fascia.
Repeat each [tenant mark](signage.md) from the [night shift](../research/identity.md) on fascia, blade and delivery door, with one luminous mark per shop.
Author original meshes and marks, and record source, license and checksum for any imported [CC0 surfaces](../research/materials.md).

## Walls

Give every solid wall `Surface::Wall` and one of the nine finishes in `Cover`: three bricks, blocks, cut stone, tiles, plaster, board-marked concrete or corrugated steel.
Take the finish with `clad()`, which leaves bare brick and stone the color they were photographed in and lets paint, tiles, plaster and steel take all of the district's color.
Keep all finishes in two texture arrays, so that a street with nine of them still draws its walls at once, and store the finish in the shelter value of each corner.
Divide each photograph by its own mean color first, so that a new one never makes a district brighter.
Lay the stains of old concrete over every wall again, 7 by 12 m and fixed to the world, so that a repeating picture never shows on a long wall.
Darken the lowest 70 cm with street dirt and let soot run down from both ends of a window sill, which costs no geometry.
Give large structures and anything without texture coordinates a finish with `laid()`, whose picture lies over the world, but never anything that moves.
Keep poured concrete warm and calm: plates of formwork 1.2 by 2.4 m in slightly different tones, the holes of their ties and streaks below each joint.
Continue the same wall between the apartment windows and match its courses with the house below.
Set the panes 17 cm behind that wall in frames of their own, pale on every second finish, with a jamb, a head and a sill that catch the light differently.
Show a room with a ceiling and a back wall behind each pane, light up every fourth of them at night, and close some of them with blinds or curtains, all of it in the shader and faded out before a bay gets as small as three pixels.
Paint balconies and ledges in the muted `coats`, as old dull paint and never as bare metal or car lacquer, which would mirror every lamp of the street.
Let the panes of an office tenant, seven bays along one floor, share their glass and the height of their blinds.
Fade the differences between panes from about 125 to 500 m and let the edges of the floors carry the drawing instead, or a skyline looks like a checkerboard.
Hang downpipes, cables, air conditioners and meter boxes only where no window is, with `hangings()` on every second strip between two bays, and put iron stairs on some old houses.
Watch their triangles, because the city has 25,000 such strips and every one of them also casts a shadow.
Paste `bills()` on blank side walls and give every fourth of them a mural.
Leave all of it out of the second step of detail, keep every rod at least 4 cm thick against flicker and make none of it solid.

## Windows

Let every pane mirror the sky and the houses across the street, in [Panes.ush](../../Source/NightspanEditor/Panes.ush), by day and by night.
Read the sky from the cube that [lacquer and glass](coachwork.md#lacquer-and-glass) use, and take height and brightness of the houses from the [light of the surroundings](lighting.md#light-of-the-surroundings), so a window low in a narrow street shows walls and one high above the roofs shows sky.
Place these houses 26 m away, 19 m wide each and with windows of their own, of which every fourth is lit at night, so that the picture slides from pane to pane as one drives by.
Do not use the street film of the cars for them, because its steps would show on a large flat wall.
Hang each pane up to half a degree out of true and bow it a little, which breaks the picture at every frame, and fade that out before a bay gets as small as three pixels.
Throw back 11% straight ahead from the glass of a flat and 22% from a coated office pane, all of it at a grazing look, and let the room behind fade by as much.

## District kits

### Crown | Splitlight Exchange

Raise two silver fins to 216 m and 204 m above the street, leaving a 24 m through-slot above 165 m with its opening facing the high bridge.
Run amber maintenance lights down the inner faces and keep the slot empty through every mesh reduction.
Surround it with 25 to 40 office floors at 3.9 m spacing above podiums, pairing blue glass and silver spandrels with amber hotel canopies over recessed drop-offs.

### Lantern | Ladle Hall

Terminate the market bend with three stepped tile gables, the middle ridge 27 m high above the Three Ladles corner counter.
Fit four to eight floors on 6 to 12 m shop lots, with brick party walls, stacked balconies and kitchen flues on the alley side.
Fold red lacquer shutters back into deep jambs and hang ivory paper shades below the awning so the lit counter reads between dark neighbors.

### West Quay | Wakebell Terminal

Lift a folded brushed-metal roof from 9 m at ticketing to a 21 m seaward lip on paired branching columns visible from the garage.
Repeat 12 m truss bays over the waiting hall and expose the gutter in each valley down to the column drain.
Keep adjacent parking decks below 15 m with open slab edges, ramp landings, warm stair cores and ribbed steel kick plates at the garage mouth.

### Breakwater | Sounding Gate

Set a 14 m white radar dish on a 36 m concrete control shaft beside the flood gate, offset from its two squat winch houses in the bridge view.
Seat the dish on a fork and bearing ring above a railed service platform, with cable trays descending to the control room.
Step oxide-red repair sheds down to the perimeter road, exposing hoist rails over sliding doors and tide stains below raised equipment plinths.

### Kiln | Rimehook Lift

Mark the low-span landfall with a yellow 72 m quayside crane, its raised boom crossing open sky above two horizontal working booms.
Place portal legs on parallel berth rails and connect the boom stays to a backstay frame above the landward counterweight.
Keep cold stores 10 to 16 m high with insulated white panels, dark dock seals, reefer sockets and overhead pipe racks clear of the truck gates.

### Helix | Orbit House

Thread a 114 m mast through a tilted maintenance ring 42 m across on three radial braces, exposing the ring's broad face to the long approach from Kiln.
Set pale ceramic lab wings four to seven floors high around sunken courts, with continuous dark glazing and teal soffits at the skywalk landings.
Align service stacks with opaque stair bays and leave a full 12 m gap between wings to reveal the mast on the inside of the bend.

### Northline | Fanlight Station

Fan three offset barrel roofs across the tracks, stepping their apexes from 18 to 30 m toward the bypass exit.
Spring steel ribs from paired platform piers every 9 m and expose the end trusses against warm clerestories.
Step buff brick housing uphill in six-floor terraces with recessed loggias, bicycle stores and tiled stairs facing the station forecourt.

### Highbank | Redwatch House

Set a single red beacon atop a 24 m open lattice tower above a low slate relay house on the ridge, visible across the last two uphill bends.
Bench two to four floors of housing into the contour with uphill garage entries, downhill balconies and muted lilac tile at stair landings.
Break retaining walls into lifts up to 3 m high with planted setbacks, weep holes and dark runoff below each joint, keeping the overlook open toward Crown.

## Six garages

The six enclosed road garages are listed as `Garages` in `NSWorld.h` and drawn by `NSGarageRooms.cpp`.
Each stands on an ordinary street, with a door 7.6 m wide and 4.3 m high and a lowered kerb in front of it.
All of them share one room, 17.5 by 19.2 m under a 5.2 m ceiling, with the pad 8.5 m behind the door.
Keep the floor between `low` and `high` empty and furnish only the strips along the walls, so the longest vehicle and the camera around it always fit.
A square amber board with Phosphor's garage icon marks every garage in both directions of its street, in the color of the pad.

| Garage | House | Room |
| --- | --- | --- |
| Crown, Shore Street | Black stone and brass fins at the foot of an office tower | Dark polished floor under a frame of light, the skyline in brass |
| Kiln, Kiln Coast Road | Corrugated port shed, its board on the hook of a crane | Steel trusses and enamel lamps, an anchor between life rings |
| Northline, Foundry Avenue | Brick engine house with round fanlights and letters on the roof | Brick vaults between iron girders, a train of gears |
| Highbank, Highbank Pass | Stone and timber lodge with glass gables | Open to the valley at the back, three ridges cut from timber |
| Skyport, Airfield Road | White hangar with a line of light around its arch | Ribs of light across walls and ceiling, a propeller |
| Speedway, Paddock Road | Dark glass under a long roof blade, with a checkered band | Honeycomb of light tubes, the course drawn in light from its real roads |

The door opens for a player who turns in or drives out and shuts behind them, with the sound of its rollers.
It waits for the camera as well, so a car that stops right behind it stays in sight.
It moves faster for a faster car, so it is all the way up two metres before the nose is there.
During a race or a Chase it stays shut and solid, except for somebody who is still inside.
Four soft lamps point straight down and end at the walls, because lamps in a building cast no shadows.
They are left out of the reflections, so the floor mirrors only the lamps one can see.
Walls and ceilings carry a little light of their own in the color of the lamps, and the picture's white balance and exposure settle on it inside.
Everything inside is drawn only in the closest tiles, where the door can be open.

Three more pads sit outside these six garages.
West Quay is the starting point, and [Hangar 3](../../README.md#flying) is the only place to choose a plane and [West Quay Dock](../../README.md#boats) the only place to choose a boat.
The white hangar on Airfield Road is Skyport Garage, for cars and bikes.

## Skywalks and roofs

Connect Helix lab cores across the road with a 30 m enclosed span, a 4.5 m clear corridor and two 3.6 m deep steel side trusses divided into six panels.
Align both landings with finished floors, use a fixed bearing at one end and a sliding bearing under a joint cover at the other.
Carry transverse floor beams between lower chords, return the ceiling into the lobbies and show the underside seams, drain and recessed maintenance lights from the road.
At Wakebell use a 24 m covered passenger walk with open sides, mesh guards and twin plate girders between the parking stair and ticket hall.
Keep every fitting at least 5.5 m above the highest road point below, shifting the entire crossing to another bay if it hides an advance board or signal.
Give each walk one owner, index it in every touched cell and keep both landing recesses visible whenever the span draws.
Cap every shell seen from a bridge or ridge, continuing lift cores into overruns and grouping plant on raised curbs beside the risers.
Pitch flat roofs 2% toward drains, cut overflow scuppers through 1.1 m parapets and leave a 1 m service path from the stair door to screened fans.
Keep broad roof seams, dark ponding at low points and screen shadows visible from above before adding conduits or handrails.
Every flat roof is a `flatRoof` in `NSBuildings.cpp`: a deck 78 cm below the coping, the inner side of the parapet and the sheets that turn up at its foot.
`covering` picks bitumen sheets, gravel or a pale membrane by district, and `Roof.ush` draws their seams, patches and stains and the puddles that stand in the low spots after rain.
`servicedRoof` sets out the furniture of the infill houses after a plan, with the stair house and the machines at one end, solar panels, gardens or a terrace at the other, and a path with a cable tray and low lamps between them.
Roofs that slope are folded metal sheets, and the cooling towers on top of the offices show only their fans.
Everything on a roof stays within 3 m above the height of its lot, because the nearest road passes at least 6 m above it, and no car can hit it.

## Detail by distance

Use the [shared distance bands](performance.md#detail-and-travel) measured horizontally from the nearer of driver and camera to the closest point on the chunk bounds.
On [both presets](../research/rendering.md), keep detail for 32 m beyond each boundary and until the replacement is ready.

| Core | High | Visible geometry |
| --- | --- | --- |
| 0 to 128 m | 0 to 192 m | Recesses, lit ceilings, blind depth, fasteners, drain fittings and legible tenant marks |
| 128 to 384 m | 192 to 640 m | Instanced bays, opaque window tiles, canopy depth, balcony slabs and truss chords |
| 384 to 896 m | 640 to 1,536 m | Merged block shells, courts, stepped roofs, open spans and filtered window masks |
| Beyond 896 m | Beyond 1,536 m | Individual landmark proxies to the visible horizon |

Batch repeated parts by [cell, mesh and material](../research/streaming.md) and bake the same occupied room groups into every coarser mask.
Keep landmark proxies resident, excluding their geometry from block merges so the detailed replacement never doubles a light or fills a gap.
At 960 internal pixels across and 90° horizontal view, preserve at least four pixels of sky between Crown's fins from the westbound bridge crest.
At fixed exposure, keep average window luminance within 10% across a swap and reject any visible change to a landmark opening, walk clearance or roofline during a reversal.

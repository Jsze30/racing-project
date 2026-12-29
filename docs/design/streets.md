# Street construction

The shared C++ scene library builds each street from the [Port Sable road graph](README.md) in meters.
Consume its alignments, elevation controls, deck IDs, lane widths, permitted movements and structure limits unchanged.
Generate one indexed surface for each connected deck before dividing it into [streaming cells](../research/streaming.md).
Upload visual sections with collision disabled and keep the full driving surface and barrier faces resident for simulation.

## Sections and seams

Use horizontal arc length `s` for grade and integrate actual 3D lane length separately for traffic and paint.
For horizontal unit tangent `T = (tx,ty)`, positive offset `u` goes right along `R = (-ty,tx)`.
Place each row vertex at `XY = C(s) + uR` and `Z = h(s) + b(s)u - c(s)|u|`, where `b` is signed bank and `c` is crown slope.
Use a 2% crown on ordinary two-way streets, reducing it to zero as signed bank takes over on curves.
On a divided carriageway use a single outward 2% fall unless the graph specifies bank.
Fit cubic Hermite elevations through control heights with shared grades `dh/ds = rise / horizontal run`, multiplying endpoint grades by the horizontal interval for normalized interpolation.
Ease changes in bank, crown and shoulder width using `3t² - 2t³` over the full transition.
Derive upward normals from the longitudinal and transverse surface derivatives so changing bank affects pitch at the edges.

Insert rows at controls, section changes, junction cuts, structure ends and cell cuts.
Subdivide to at most 8 m between rows, 20 mm horizontal chord error at either edge and 3 mm vertical error across the driving surface.
Include vertices at crown, lane, shoulder, gutter and curb breaks and split each quad along the diagonal with less normal discontinuity.
Collapse a taper ending at zero width to one triangle and reject reversed faces or crossing offsets with the offending road ID and station.
Compute each cut once in double precision, sharing positions, normals, lane distances and triangle edge splits across both neighbors.
Lock these boundary vertices through every LOD and keep reconstructed edges within 1 mm after Unreal conversion.

## Curbs and intersections

On urban streets add a 0.35 m gutter dropping 20 mm to a 150 mm curb with a 20 mm bevel and a 1.8 m default walk beyond it.
Lower the curb flush at crossings over 1.5 m on each side and carry the gutter around the corner.
Lay ribbed plates of buff stone behind the lowered curb, drawn only, so that no tire feels them.
Set grated inlets just upstream of returns and at sags, with flush metal covers, patched seams and puddles clear of drains.
Use dark stone joints in Lantern, brushed steel edges on West Quay and chipped yellow loading curbs in Kiln.

At an explicit same-deck junction sort outward arms by heading and union their paved footprints in plan.
Trace the exposed boundary so a T keeps its far curb and a skew crossing retains its actual angles.
Round each inside sidewalk corner by intersecting the two curb tangents offset into the sidewalk by 6 m locally or 10 m on the quay and freight turns.
Project the arc center back onto each tangent for the endpoints and sample the intervening arc to 20 mm chord error.
For a 90° corner each setback equals the radius, while a sidewalk wedge of angle `θ` needs `r / tan(θ/2)` along each edge.
For an acute wedge that exceeds available frontage, shorten the radius to fit and check the [combined fleet sweep](mobility.md#pavement-and-movements) with 0.25 m side clearance.
Increase the radius where clearance requires and frontage permits, flagging an infeasible turn for graph review instead of clipping a lane or extending a curb across another mouth.

Cut perpendicular to each arm at the farther tangent point, continuing the shorter return with straight curb to the same row.
Fit a plane through the node height by least squares against incoming grades expressed along outward tangents.
Blend the approach surface to that plane over the last 15 m before each cut using the same cubic easing, preserving fixed elevation controls.
Shorten overlapping blends to half the available run and flag any conflict with fixed heights or grade limits.
Constrained-triangulate the junction once in XY with cut rows locked and raised islands as holes, then lift it onto the plane.
Sample connector heights from this surface and sweep [traffic movements](../research/traffic.md) over it to locate conflict areas.

## Stop boxes and paint

For each controlled approach project the nearest crossing edge or conflicting sweep onto each inbound lane, taking the first obstruction.
Set the downstream edge of a 0.40 m white stop bar 2 m upstream of that limit across the inbound group.
Use the most restrictive lane for a common perpendicular bar, splitting groups around islands or staggered mouths.
Reserve the preceding 6 m of each lane as its stop box, ending at the upstream paint edge used by traffic as the stop line.
Keep the box clear of arrows and street furniture and face the corresponding signal heads toward its center.
Read lamp aspects from the same movement permissions and simulation clock that control entry.

At corners and stop boxes clip the junction mask to the paved outline and project it across adjoining strip cuts in one local XY frame.
Apply [markings](../research/streets.md) in the opaque pavement shader so paint and expansion joints add no collision step or overlapping faces.
Use 150 mm white right edges and lane dividers, with yellow against opposing flows and along divided left shoulders.
Use 3.05 m strokes and 9.14 m gaps for through lanes, switching to 0.91 m and 2.74 m where a lane changes function.
Trim longitudinal paint at crossings and bars, guiding ambiguous turns with 0.61 m strokes and 1.22 m gaps along connector boundaries.
Carry the starting dash phase through each cut, adding unwrapped local distance before taking the remainder in the shader.
Filter edges over one pixel and sample original arrows and bars from the junction mask.
Use the same paint footprint for tire surface queries regardless of visual filtering.

## Wear

A road photo that is even in itself turns into plain grey a few meters away, because its 5 mm stones average out there.
[Road.ush](../../Source/NightspanEditor/Road.ush) therefore shows coarser copies of the same stones as soon as a pixel covers more than one of them.
Every asphalt vertex carries its lane and its station, so wheel tracks, oil drops, tar and repairs follow the lanes through each bend.
Mark open ground, junctions and lots with lane 0, where nobody keeps to a line.
From one map of 128 × 12.8 m come sealed cracks, open cracks, repairs and stains, so nothing repeats within one view of the chase camera.
Keep asphalt a neutral gray, for stone and bitumen have no color of their own and a tint soon looks like water.
Give every street an age in the color of its vertices, `streetAge` in [NSRoadMesh.cpp](../../Source/Nightspan/Drive/NSRoadMesh.cpp), and open more cracks and pour more tar with it.
Dry asphalt returns 5% of the light in its first year and 10% after thirty, so that a fresh block or lane shows at first sight, while cracks stay thin and few.
Keep highways and ramps young, smooth and dark, and the pass old.
Pave the side streets of Lantern with setts and the streets of Kiln and the big bridges with slabs of pale concrete, `streetFinish` in the same file, and let a junction follow its streets.
These are looks only and change neither grip nor sound.
Lay single lengths of a lane again, darker and without cracks, with a joint at either end.
Let the wheel tracks wander by a hand and come and go over 20 to 60 m, because two even dark bands per lane look like a zebra.
Darken them for good only where cars brake and wait.
Cut patches with round corners, frayed edges and a band of tar, and saw only trenches straight.
[Paint.ush](../../Source/NightspanEditor/Paint.ush) wears lines and arrows a little in the wheel tracks and along their edges but never moves them, and leaves stop bars and crossings whole, because all of them have to read at 160 km/h.
Below the lines lie red lanes for buses on Quay Boulevard and Foundry Avenue and red or ochre fields under the crossings of Lantern and Crown, all of colored asphalt that stays a little darker than the road beside it.
A stroke carries its lane in its metal and the age of the street in its finish.
Mill a rumble strip into both shoulders of a highway, in the same shader and without any effect on the tires.
In front of a junction the drip line widens and the tracks darken over the last 26 m, only on the side that drives toward it.
The race track keeps the seams of the paver but no wheel tracks, and its groove stays with the racing line.
Pave it in strips of 4 m with a dark seam between them, and let the sun bleach the asphalt above the line toward the wall.
Its groove is 4 m wide on a straight and three times as wide in a turn, and thin lines of single tires run through it and fray its edges.
Lay one of its strips again here and there, a little darker.
Lay pairs of tire marks from the grid and the pit boxes, out of the pit lane and through the turns in the material of the paving, so that only their color shows.
Crumbs of rubber drift together above the groove, thickest in the bends.
Asphalt with a lane carries these two in its finish, where 0.55 to 1 means how long cars wait or how thick the crumbs lie.
Leave drips of oil in some of the free bays of a lot.
Up close every other cloud of concrete shows the broad cut of its photo, so that no scratch stands in a row.
Ring the iron covers with dirt.
Polish the wheel tracks only while they are dry, and keep wet ground at a roughness of 0.11 or more.
The engine looks for mirror images with a few coarse steps, so a perfect film would lose the thin lines of neon.
Pour runways and aprons in slabs of 6.4 m, with black rubber where airplanes land and turn, oil under each stand and puddles along the joints.
Pave taxiways and shoulders in strips like the race track, without the cracks of a street.
Deck the wooden ramps of the jumps with boards of 22 cm that show their gaps, grain and screws, and let the tires blacken four tracks on them.
Cast the gutter in lengths of 3 m, and let it collect sand and leaves at the curb, and after rain water with a sharp edge, in [Slab.ush](../../Source/NightspanEditor/Slab.ush).
The same shader rubs black tire marks along the face of the curb.
On walls, piers and barriers of a highway [Wall.ush](../../Source/NightspanEditor/Wall.ush) lets rain draw streaks below every joint of the formwork and leaves lime where water seeps through one.
A barrier tells its height in its metal, so the road stains its foot.
Tires scrape it in long thin lines on the outside of a bend, and elsewhere only once in 50 to 150 m.

## Lawns

[Turf.ush](../../Source/NightspanEditor/Turf.ush) lays lush and dry areas, clover and bare spots over every lawn, meadow and hillside.
Never enlarge the photo of the grass for the view from above, because its blades would look like folds of cloth.
`MownGrass` shows the lanes of the mower, 2 m wide, light or dark depending on where one stands.
Turn those lanes from one lawn to the next and let them fade out between, so that no stripe runs across the whole island.

Cover what stays free behind the houses with a few large, calm pieces: lawns with winding paths in West Quay, Helix and Northline, setts with square beds in Crown, gravel with weeds and pallets in Kiln, and gravel overgrown by grass in Breakwater.
Keep them 5.5 m from the asphalt and about 1 m from every wall, so that the walk and the paving around a house stay as they are.
Draw them last and without any effect on the tires, at least 2 cm above the paving and higher from afar, or they flicker.
Plant only young trees there, more than 8 m from any street.

## Sidewalks and forecourts

Pave everything between the curb and the houses, because from the driver's seat it covers as much of the picture as the road.
Pour the sidewalk in slabs of about 1.3 m that count along the street, so their joints meet the curb at a right angle in every bend.
Cover the apron behind it with setts or pavers, because it drops up to 33 cm in a curve that bends every long joint into an S.
Give each district its own forecourts: large flags between courses of small setts in Crown, setts in Lantern, gray pavers in Helix, red ones in Highbank, mossy slabs in Northline, patched port concrete in Breakwater and Kiln and poured concrete everywhere else.
Score that concrete in bays of 3.2 m, and lay a dark course through the pavers every 6.4 m, because small stones alone have no scale from the driver's seat.
[Paving.ush](../../Source/NightspanEditor/Paving.ush) reads the kind of ground from the metal of a vertex, as `NSMesh.h` explains.
It moves each photo by whole stones from one tile to the next, so that no stain comes back when one looks from above.
Two large cuts of old concrete lie over all of it as stains, and after rain their dark spots hold the puddles.
Scatter repaired trenches, iron covers and old chewing gum with fixed numbers instead of geometry.
Let every joint fade out before it is thinner than half a pixel, because it would flicker at speed.
Gather sand and leaves in a strip of 2.2 m at the foot of each wall.
Paint lanes for trucks on the yards of the port, with slotted drains between them and black arcs where forklifts turn.
Carry that concrete up to the quay wall, where two crane rails run behind a yellow line, and grow no lawn on it.

## In front of the houses

Furnish about two thirds of the 5 to 12 m between the walk and the walls, because a bare strip tells a driver at 60 mph that nobody lives there.
[Streetside](../../Source/Nightspan/Drive/NSStreetside.cpp) measures the free depth before every half meter of a facade once all else stands, and lays one bay after the other between the doors.
Begin 2.75 m behind the curb and 1.5 m behind anything on the walk, so that both files of people keep their way.
Leave free 1.5 m to each side of an entrance, the mouth of a driveway, 11 m before a corner, every jump, stunt park and garage.
Let the shop behind a bay decide what stands there: tables where it serves food or drink, else its own goods.
Give each district one terrace of its own: hedges and square parasols in Crown, stools at a steaming counter under paper lanterns in Lantern, a wooden deck in West Quay and long rows of tables in Helix.
Line the walk between the shops, along side walls and before open yards with beds of trees, and give each street one kind of tree instead of mixing them.
Let only some streets of West Quay and Lantern blossom, with a green tree between two pink ones, because a whole avenue in pink looks like a postcard.
Put pallets, drums, reels and bins before the blank walls of Kiln and Breakwater.
Vary the gaps between the trees and leave one out now and then, because trees in step look stamped.
Where the houses stand right at the walk, hang awnings and baskets of flowers above all heads, because nothing on the ground would leave people their way.
Give every shop its own quiet cloth, height and depth, keep stripes for the exception and leave every third front without, because one cloth all along a street looks like wallpaper.
In Helix run a thin light along the stone of every bed and plant a second row on deep forecourts, because the wide campus is dark at night.
Leave about every fourth stretch empty, because a busy one only shows next to a calm one.
Draw what is thinner than a finger or hidden behind something, such as chair legs, spokes and cups, through `fine()`, which shows it only within 60 m of the eye.
Use nothing solid here but the trunks of the trees, at least 3 m from the asphalt: a car knocks over or rolls over all the rest.
A tree never breaks or falls, so leave one out where its trunk would shut the way behind it, and lay the barricades of a race as if no street tree stood there.

## People on the walks

[Passersby](../../Source/Nightspan/Drive/NSStreetLife.cpp) wear the figures of the tailor and the dock workers.
Lead two files of them along every curb, one 1.2 m behind the gutter and one closer to the houses in the other direction, and bend both around posts, benches and parked things.
Let place and clock alone decide who is where, so friends in one room meet the same people and nothing about them goes over the network.
At a crossing let them wait behind the curb, walk while both lights for the cars are red and come back a minute later.
Put a line behind bus shelters and in front of stalls, and small groups who talk on the wider walks.
Fill Lantern and Crown in the evening and leave the harbor nearly to itself at four in the morning.
Settle who is out while they are 150 m away, because nobody may vanish in plain sight when the clock moves on.
Turn heads after a fast car within 48 m.
Three in five step out of the way of one that comes straight at them, but only in the last half second, so a fast car still gets most of them.
Give those who stroll, cross and wait their own parts of the wardrobe and hand the outfits out in turn, so that no two neighbors look alike.
During a fenced race clear the course and its walks and let people watch from behind the barricades instead, dense at some places and nobody at others.
Keep everybody in one mesh on the graphics chip and [let it move them](../../Source/NightspanEditor/Walker.ush) through twelve pictures of a step and five of standing, because 170 people built anew for every picture would cost milliseconds.
A step is as long as the body advances, so no sole slides.
Give everybody within 20 m a real face with lids, lips, brows and a hairline, because at a red light the player looks right at them.
Pull a hood around the face instead of over it, and never over a helmet.
When it rains, unfold the umbrellas from the hand one after the other over four seconds, and pull up the hoods of all who carry none.

## People and vehicles

[A vehicle that meets somebody](../../Source/Nightspan/Drive/NSPeople.cpp) throws them with the body of the motorcycle rider, so there is one solver for both and the crash of a motorcycle stays as it is.
Give every vehicle an outline from its own mesh, a map of its upper and lower side in cells of about 14 cm, and push each joint out of it the shortest way.
That alone makes a low nose scoop them onto the hood, the front of a van throw them ahead and a corner spin them aside.
Test the way that both cover within a step, because at 150 mph a car moves more than half a meter in one.
Below 1.7 m/s a vehicle only pushes them aside on their feet.
Let them get up again if no blow was harder than 30 km/h and they did not come down on the head or the trunk with more than 11 m/s.
Let them lie for 0.5 to 5 s and take 1.9 to 3.4 s to rise, longer after a harder blow, over sitting or over all fours depending on the side they lie on.
Nobody stands up where a wall or a vehicle is in the way.
Then they walk back to where the clock has them, or fall behind it by the time they lost if they walk along a curb.
On the way they follow the edge of whatever is parked in front of them, and wait while a vehicle stands on their place.
Whoever walks by steps around a body on the sidewalk.
Whoever was hit harder stays down until the player is 200 m away, and does not come back for ten minutes.
Take from the vehicle only what it costs to carry a body of 91 kg along, and never damage it.
Let no vehicle throw anybody up faster than 10 m/s, about 6 m high, because at 150 mph a steep windshield would send them over the houses.
Whoever lies across the front of a motorcycle slips off to one side, because it is too narrow to carry anybody.
Let an umbrella, a crate or a case fly off on its own and stay where it lands.
Rest a body that lies still, so that a street full of them costs nothing.
Build the figure from the same clothes and the same head on those joints, so that nobody changes when they fall.
A place that wants somebody within reach of a car calls `person` while its solids are laid out, and everybody drawn into a tile by `traveller` must be out of reach.

## Barricades

Close each street course on both sides with one line that `buildBarricades` lays when the city is built, and leave open only the road behind a sprint grid and beyond its finish.
Run it along the front of a public place as along a facade, so an open lot takes no room from a race.
Look sideways every 0.5 m from the center line for the first building, wall or rail within 7 m of the course edge and let it close the course itself.
Run the line from one of these to the next behind the sidewalk, but in front of every kiosk, bench and post, because a car that slides along it must never meet one.
Let it come closer by at most 0.15 m per meter and overlap the first meter of a wall or rail, so that nobody meets its corner.
Let it narrow gently where a street becomes a ramp, but take no room before a corner for what lies behind it.
Inside a tight corner leave out the bend and let the two arms meet in one point behind both sidewalks.
Behind a bend this gives an arc round the outside, which leads a driver who missed the turn back onto the course.
Use 4.0 × 0.6 × 1.07 m concrete blocks with lit chevrons only outside a bend, and plain ones on decks, ramps and expressways.
Use 1.83 × 0.46 × 0.81 m water-filled barriers on the roadway of a side street and 2.5 × 1.1 m steel fences everywhere people walk.
Let every kind collide as a rail 0.3 m deep whose face lies on the line, so that a car slides from one to the next.
Leave a garage door free, because it stays shut during a race.
Keep every piece below the 1.1 m that the chase camera looks over.
Store them by map cell in the course, collide with them like street furniture and draw them in blocks of 512 m while a race with barricades runs.
Add and remove them only on the camera cut to and from the grid.

## Spans and bores

Carry the approach lanes and crossfall through each [crossing](../research/city.md), keeping shoulders clear of supports.
Beyond each outer shoulder place a 0.45 m wide concrete upstand 0.75 m high with steel posts every 2.5 m and a top rail at 1.20 m.
Use a continuous smooth collision face to rail height and taper its ends into approach barriers so a bike cannot catch a post.
On the high span frame the channel with paired split pylons, fan stays anchored outside the rails at 12 m intervals and a 2.4 m deep box girder.
On the low span use 1.3 m deep parallel beams, paired piers at roughly 32 m intervals and amber rail reflectors every 10 m.
End each span with a visible bearing shelf, flush transverse joint and abutment wings meeting the embankment.

Sweep one bore per direction through the northern tunnel, allowing 10 m between walls for two 3.66 m lanes, 0.80 m inner strip, 0.98 m outer strip and 0.90 m raised walk.
Widen the shell for any additional graph width and maintain 5 m vertical clearance above the highest pavement under every fixture.
Join vertical walls to a shallow vaulted soffit, close the terrain cut with flared concrete wing walls and mask exterior light inside the lining.
Face the hill around the mouths with cast concrete, ribbed every 8 m under a coping, because a photo of rock repeats at that size, and let rain wash dark tongues down from the top.
Use pale tile on the lower 2 m, dark acoustic panels overhead and recessed service doors beside the walk.

## Under the raised roads

Give the ground under every viaduct and under the ends of the high bridges a use that suits its district: parking, bus and trailer yards, markets, workshops in arches, sports and skate courts, sorting bays or planting.
[Place each site](../../Source/Nightspan/Drive/NSPlaces.cpp) in the bay between two piers after everything else, so nothing that already stands moves.
Keep it below the girders and off courses, crossings, garage doors and the run-up, flight and landing of every jump.
Lay worn asphalt under the deck in the city and gravel on the hills, let the concrete of the port run on below it, then lead a lane or a footpath from the site to the nearest street it can reach in a straight line.
Paint murals on two thirds of the piers one can walk up to and a colored foot with a number on the others.

## Public places

Give every district fuel, a school, a clinic, a fire station, a building site, a bus station, a chapel or temple, a covered hall, a pitch and somewhere for children to play, so an open lot always means something.
[Set each one by hand](../../Source/Nightspan/Drive/NSCivic.cpp) with its front on a street people drive and claim its land in `buildLots` before the first house.
Drop a place that no longer fits instead of moving it, because everything beside it was looked at from the road.
Let one large shape tell a driver at 60 mph what it is: a lit canopy, a crane, a tower with a bell, a long vault, red doors.
Let a small square take the place of the car parks on a street corner only after all other yards are laid, so the rest of the street keeps its yards and its barricades.
Write its name once, large, and light the canopy, the door or the pitch at night, not the whole lot.
Lower the curb where cars drive in, and keep that way free on both sides of the sidewalk.
Rest every part on the land under it, because the lots of Northline, Lantern and Highbank slope by up to a meter.

## The islands of the race track and the airport

Leave no flat lawn between the roads of the two islands: give every piece of ground a use that a driver understands at 100 mph, or plant it with an edge.
Show the race track on a race weekend, with camps of motorhomes and tents, kart tracks, markets, shuttle buses, team trailers and car parks that are fullest next to the main stand.
Line the airport's roads with hotels, rental lots, long stay parking, cargo halls, fuel tanks and a fire station, and its runways with a lit fence, a radar and approach lights.
Keep the circles of the moored airships, the runway entrances and everything below the approach of runway 3 low or empty.
Plan them in `outskirtsLots` with the same lots, yards and buildings as in the city, and let the free areas fill themselves from lists of uses.
Keep the track with its run-off, the stand's promenade, the gates and the ground behind every ramp free.
Pave from the sidewalk to every shop front and hotel, lay an asphalt lane along the doors of every hall, and let gravel ways end in ragged grass.
Build motorhomes from the parts of the city's buses and trucks, because cars drive right past them.
Draw only a few parked cars per row in full, because a full car park holds more triangles than a whole block of the city.
From far away, draw buses and trailers as plain boxes.

## Lighting and distance budgets

Mount [roadway fixtures](lighting.md#fixtures-and-reflected-color) 8 m high every 24 m along continuous stationing, shifting poles clear of signals and sight lines.
Set poles 0.6 m behind the curb or outside the rail and aim the unshadowed spots 15° inward from vertical.
Bake each fixture's diffuse footprint into deck-local shading, then crossfade its contribution to a live light near the driver so passing cars receive light without doubling pavement brightness.
Prioritize visible fixtures ahead on the current deck, suppress spill through stacked roads and reserve moving shadows for headlights.
Run continuous 4000 K strips above the tunnel lane centers and sample [steady illumination](lighting.md#northline-portals) every meter on pavement and lower walls.
With headlights off target 2.5 cd/m² average in the bore, maximum/minimum ≤3.5 and at least 0.84 cd/m² average for 174 m outside each portal.

Batch poles, grates and rail posts by cell and material, replacing distant geometry with filtered opaque masks.
Use these provisional [Core and High](../research/rendering.md) budgets per 100 m of ordinary street, counting both sides and excluding landmark structures.
Use the [shared distance bands](performance.md#detail-and-travel) and their 32 m retention margin for each chunk.

| Detail | Core range | High range | Triangle target | Retained features |
| --- | --- | --- | --- | --- |
| Near | 0-128 m | 0-192 m | 12,000 | Bevels, grates, posts and live spots capped globally at 6 Core or 12 High |
| Street | 128-384 m | 192-640 m | 3,000 | Curb profile, solid rail strips, lane paint and emissive heads |
| District | 384-896 m | 640-1536 m | 600 | Deck ribbon, edge contrast, portals and continuous lamp rows |

Beyond these ranges retain resident road ribbons and skyline proxies for pylons, stays and visible spans, keeping signals readable throughout the braking distance.
Reject visible seam flashes, floating bars or disappearing exits from the lowest cockpit and leaning bike views with bloom and screen reflections disabled.

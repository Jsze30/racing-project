# Port Sable road and terrain plan

Use the [city coordinates](README.md#one-city) in meters and one graph for [street construction](streets.md), traffic, recovery and the map.

## Land and water

Clip the city to X [-3200,3200] and Y [-2700,2432], with water at Z 0 and ordinary streets at Z 6.
South of it lies the outer bay with the Skyport, whose site plan is in `NSSkyport.h`.
Cut the following [harbor polygon](../research/geography.md) at the city's south edge and subtract the island from the water.
```text
(-2220,2700) (-1400,2400) (-800,2080) (-760,900) (-840,650)
(-700,390) (-680,-290) (-400,-700) (430,-700) (730,-390)
(730,420) (820,420) (820,840) (690,840) (690,1740) (1280,1740) (1280,2100) (1980,2480) (2400,2700)
Island: (-395,930) (300,890) (410,1070) (410,1710) (220,1810) (-395,1810)
```

Assign dry parcels by the first matching row, including lower bounds and excluding upper bounds except at world edges.
Use the road ID to label structures over water and split surface district labels at the same boundaries.

| District | X | Y |
| --- | --- | --- |
| Breakwater | Island polygon | Island polygon |
| Highbank | -3200 to -400 | -2700 to -1100 |
| Northline | -400 to 3200 | -2700 to -1100 |
| Crown | -3200 to 0 | -1100 to 180 |
| Lantern | -3200 to 0 | 180 to 900 |
| West Quay | -3200 to 0 | 900 to 2432 |
| Helix | 0 to 3200 | -1100 to 180 |
| Kiln | 0 to 3200 | 180 to 2432 |
| Skyport | Everything south of the city | 2432 to 4480 |

Start with a flat reclaimed shelf, vertical quay walls and a bed at Z -10, sloping to -18 south of Y 900 over 300 m.
For the ridge take the greater of shelf height and `6 + 78 × clamp(1 - ((X+750)/1260)² - ((Y+1550)/540)²,0,1)`.
Fit ground to the pass out to 12 m from its center, blend back over 65 m and retain steep cuts with stepped concrete walls.
Carry at least 12 m of rock above the north bore roof between portals, cutting vertical faces at its mouths and clearing all exposed approaches.
Keep terrain below viaducts unchanged and reserve ground beneath each cross street for the lower deck.

## Bypass and crossings

Build B clockwise around corners (-2600,-1450), (2600,-1450), (2600,1350), (-2600,1350) with 500 m circular fillets at all four corners.
Trim each leg by `radius × tan(abs(turn)/2)` and join the tangent points with the signed arc, also using this construction for scenic bends.
Carry B at Z 16 on piers except in the ridge and on the high span, with a 90 km/h limit and 4% inward banking eased over 80 m at bends.
Use the [divided section](../research/city.md) with two 3.66 m lanes each way, a 2 m median and 0.8 m inside and 2 m outside shoulders.
Keep B.NW (-1750,-1450) to B.NE (250,-1450) straight in twin bores, retaining the same elevation and lane centers throughout.
Along the south leg place B.HW at X -1150, B.HC at -750 and B.HE at -350 with Z 16, 36 and 16 respectively.
Between B.HW and B.HE set Y to `1350 - 32 × sin²(π(X+1150)/800)` and place a flush deck joint at the crest.
Use zero endpoint grades on each cubic Hermite interval for a 7.5% peak grade, with pylons at X -900 and -600 and no piers between.
Keep deep shipping berths south of the crossing and run the low span B.LW to B.LE from X 350 to 1150 at Z 16.
Under the bay run M along Y 0 between M.W (-1500,0) and M.E (1500,0), with signals only at those surface ends.
For absolute X of 1500, 1400, 650 and 0 set Z to 6, 6, -24 and -24 with zero grades, giving a 6% maximum.
Use open cuts to M.PW and M.PE at X ±1100, then paired covered bores at 70 km/h, passing beneath the waterfront streets.

## Speedway banking

Bank the oval 24 degrees in the turns, 11 degrees in the bow of the front stretch and 2.5 degrees on the back stretch.
Real ovals lie in the same range, with [24 degrees and 5 on the straights at Charlotte](https://www.charlottemotorspeedway.com/fans/track-facts/) and [31 degrees and 2 to 3 on the back stretch at Daytona](https://en.wikipedia.org/wiki/Daytona_International_Speedway).
Raise the cross slope evenly from nothing 10 m inside the lower edge to all of it at the middle of the road, so nowhere does a wheel meet an edge.
Start to raise it 100 m before the bend begins and end it 100 m behind, over 360 m each time.
Join the 4 m points of the middle line with a curve, because a chain of chords shakes a car at top speed.
Take picture, ground, road query and the opponents' lines from the same `climb` and `incline` in `NSSpeedway.cpp`.
Pave the pit lane darker only as far as its wall reaches and end it there in a straight joint, so its ramps look like the apron they run into.

## Access and junction IDs

Place diamonds Q, I and K on B at X -1500, 0 and 1500 on the south straight, above north-south arterials.
Place W and E at X -2600 and 2600 on Y -420, above the east-west feeders to the pass.
For each diamond use local coordinates (a,b) centered on B with a increasing east on the south straight or south on the side straights and b pointing right.
Name the surface nodes by diamond plus R or L at (0,75) and (0,-75), so QR is (-1500,1425) and QL is (-1500,1275).
For positive travel branch at (-350,0) and rejoin at (350,0), suffixing the diamond ID with Roff and Ron respectively.
Run one-way ramps from the outside lane to R and from R back to the outside lane, rotating both paths 180° for Loff and Lon.
Offset ramp centers from the outside lane center to b 75 with `3t² - 2t³` along each 350 m run and ease the 10 m height change only over the separated portion.
Use a shared paved fork until the 4.3 m ramp and shoulders clear the mainline, then separate barriers and preserve 5 m headroom over surface roads.
Signal both ramp terminals with the crossing arterial as the through movement and prohibit wrong-way turns onto off-ramps.
Reserve 390 m of clear approach to each fork and repeat the [district arrows](driving.md) at 200 m and the split.

## Surface streets and start

Generate each rectangle by intersecting every listed column with every row, connecting adjacent nodes both ways and using absolute X west or east as indicated.
Name each surface node `S(X,Y)` using signed integers, substituting the named IDs above wherever coordinates match on that deck.

| District | Absolute X columns | Y rows | Block size | Centerline km |
| --- | --- | --- | --- | --- |
| Crown | 900 to 2100 by 200 | -900 to -180 by 240 | 200 × 240 | 9.84 |
| Helix | 900 to 2100 by 300 | -900 to -180 by 240 | 300 × 240 | 8.40 |
| Lantern to West Quay | 900 to 2100 by 150 | 180 to 1020 by 140 | 150 × 140 | 15.96 |
| Kiln | 900 to 2100 by 300 | 180 to 1020 by 280 | 300 × 280 | 9.00 |

Join the northern grids across Y -900, extend both Y -420 feeders to X ±2900 and bridge the row gap from Y -180 to 180 on columns ±900, ±1500 and ±2100.
Add Northline streets from Y -900 to -1800 at X 900 and 1500 with crossbars at Y -1150 and -1800, passing below B.
Extend X ±1500 south to Y 1700 through Q and K and connect IR and IL along X 0 between the two sides of the island loop.
Use 16 m [arterials](../research/city.md) on X ±1500, the feeders, M, the island spine and Y -900, with two 3.05 m lanes total on local streets.
Signal the ±1500 spines at Y -900, -420, 0, 180, 460, 740 and 1020 with northbound green offset by `(1020-Y)/15` seconds under the [shared cycle](mobility.md#signals-and-priority).
Use the same progression from the south terminal of each diamond toward the north or from west to east on feeders, matching Q and K to their spine offsets.
Give other side streets yield control at arterials and all-way stops where local roads cross.
Run the ferry street from (-1500,1100) to (-900,1100), returning north at X -900 to Y 1020.
Place the garage pullout G at (-1160,1110,6), yaw 0°, in a traffic-free 32 × 8 m apron with an eastbound taper back to the ferry street over 40 m.
Keep B.HC and the first pylon visible and sign the route via (-900,1020) west to the quay spine then south to Q.

## Streets left by the working harbor

Tidemark Drive follows the original seawall from the north end of Lantern, around the basin to Helix.
The newest stretch of North Bank Boulevard cuts straight across the reclaimed ground behind it.
Keep the water side of Tidemark low so the driver can look back at the Exchange while turning through the three long curves.
The ground between the sidewalk and the quay wall is one connected park: a planted edge with a row of trees along the street, lawns, and a walk with a rail, lamps and benches at the water.
Every 200 m the row of trees opens for a view, a curved gravel way leads through to the water every 100 to 125 m, and nothing solid stands within 10 m of the asphalt.
The park changes every 100 to 250 m between a wood, a meadow with single broad trees, blossom, and birches.
Where it is deep, uneven groves with seats and picnic tables stand between the lawns and the water.
Put no ordinary building there, and leave the rail out where a jump or a deck crosses the quay.
About every 130 m a place breaks the lawns: a ball court or a pitch, pools, a cafe, a playground, a kiosk, a square with water jets, steps to sit on, a boat hire or a small stage.
At night the lamps along the ways and in the grass light the trees, and strings of bulbs or paper lanterns hang between some of them.
Lamps every 24 m on the walk at the water draw the shore as one line of lights from across the harbor, and a lit name at the street shows the way to each cafe and stage.
Give each shore its own stones and plants: wood and red cloth in Lantern, polished stone and clipped hedges in Crown, pale paving, grasses and teal light in Helix.
Bourse Road and Campus Road join the two ends at Y -180.

West of the survey grid, Cinder Cut follows the former boiler tramway to Market Street.
Winch Road runs below the bypass to the old cable sheds on West Quay.
On the opposite shore, Cold Store Way passes below the low bridge and joins Ballast Loop at Foundry Avenue.
This lets a driver follow the route that Rimehook trucks used before the freight approaches opened.
The broad bends on Carriage Way trace the southbound departure track from Northline.
Temper Road follows the switching lead that once fed the kilns.

Together the 15 links add about 13 km of drivable road.
Use the same road graph for their curbs, lots, signals, traffic, recovery and navigation.

## Scenic alternatives and length

Round the island loop at X ±300 and Y 1000 and 1700 with 70 m fillets, keeping both underpasses clear for views of the quay and cranes.
Continue each outer feeder endpoint south along absolute X 2900 to Y 2200, then via (2200,2200), (1500,1950) to its spine at Y 1700 using absolute X and 140 m fillets.
Join the same endpoints via the following Highbank pass controls in west-to-east order with 75 m fillets.
```text
P.W (-2900,-420) (-2900,-2060) (-2530,-2450) (-1750,-2450) (-1750,-2060)
(-2400,-1850) (-2400,-1630) (-1650,-1630) (-1400,-1330) (-1100,-1330)
(-860,-1970) (-550,-2360) (0,-2180) (1150,-2360) (2360,-2220) (2900,-1780) P.E (2900,-420)
```
Ease Z from 6 to 108 over the first 5300 m, hold to 5500 m and ease back to 6 over the remaining run.
Place P.View at station 5400 with a 40 × 7 m south turnout, a low rail and a clear view down to Crown.
Count 43.20 km of grids, 15.14 km for B before the bridge deflection and 11.75 km of trimmed pass for approximately 70.09 km before links and ramps.
Verify at least 60 km from G by summing reachable 3D centerline intervals once per physical road, excluding lane copies, shared forks, turn connectors and inaccessible service yards.

# Harbor geography and road hierarchy

Hand-draw the coast, ridge, crossings and main roads, then generate local streets and lots offline from those constraints.
Keep all coordinates, names, terrain, signs and minimap artwork original.

## A harbor drivers can navigate by sight

- Bend the rocky **west peninsula** south from the mainland to shelter a bay that opens to the south.
  Put a night market on the old inner coves, straighten the reclaimed waterfront for a tower district and leave the ocean cliffs exposed.
- At the **harbor mouth**, run a high bridge east from the peninsula across the shipping channel to a shipyard island, then a low viaduct across the shallows to the east bank.
  The [Bay Bridge](https://mtc.ca.gov/operations/programs-projects/bridges/san-francisco-oakland-bay-bridge) shows how channel depth and an island can justify visibly different spans.
  Give the island its own exit and a public perimeter road with views back toward the towers.
- Give the **east docks** a dredged basin off the main channel, with long berths and on-dock rail like [Terminal Island](https://portoflosangeles.org/business/terminals/container/everport-terminal-services).
  Keep through traffic outside the gates and use the crane line to mark the east bank at night.
- Close the loop at the **north ridge** with a fast tunnel under a spur and a slower residential pass above it.
  Add a mid-bay tunnel from the towers to the warehouse district so drivers can take either half of the loop.
  [Hong Kong's Aberdeen Tunnel and Western Harbour Crossing](https://www.td.gov.hk/en/transport_in_hong_kong/tunnels_and_bridges_n/location_map/index.html) give useful length references of 1.9 km and 2 km respectively.
  For a proposed 150 m climb at 5% average grade, reserve 3 km of horizontal run on each approach before placing the summit overlook.

## Street generation

Use the [FHWA hierarchy](https://epa-sprg.ornl.gov/documents/2023_FHWA_Functional_Classification_Guidelines.pdf#page=11) to give each road a job.
Connect the bridges and tunnel by ramp-access expressway, link districts by signalized arterials, feed those with collectors and reserve driveways for local streets.
Only join roads at the same elevation or via explicit ramps.

Use [Chen et al.'s street modeling approach](https://www2.cs.uh.edu/~chengu/Publications/streetModeling/street_modeling.html) to guide each district's street directions.
Follow contours uphill, align long blocks with freight tracks and rotate short market streets around the old coves.
Preserve hand-built junctions when regenerating a district, and derive lanes, traffic routes and the minimap from the same road network.

[Boeing's OSM study](https://link.springer.com/article/10.1007/s41109-019-0189-1/tables/1) reports median street segments of 61 m in Hong Kong and 94.4 m in San Francisco, with four-way intersections at 17.4% and 45.4% of nodes respectively.
Use those citywide contrasts to spot an overly uniform grid, without imposing district quotas.

## Public repository boundaries

- Study [OpenStreetMap road roles](https://wiki.openstreetmap.org/wiki/Key:highway), but leave extracts, traces and tiles out.
  For public OSM-based output, [game credits](https://osmfoundation.org/wiki/Licence/Attribution_Guidelines) can credit [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) and link to the license.
  If a derivative database underlies that output, [ODbL sections 4.4 to 4.6](https://opendatacommons.org/licenses/odbl/1-0/) also require share-alike licensing and an offer of the machine-readable database or complete changes.
- [Natural Earth](https://github.com/nvkelso/natural-earth-vector/blob/master/LICENSE.md) is public domain, but its [finest scale](https://github.com/nvkelso/natural-earth-vector) of 1:10 million suits regional silhouettes only.
  [USGS 3DEP](https://www.usgs.gov/3d-elevation-program/about-3dep-products-services) offers unrestricted bare-earth elevation data for studying plausible slopes, with no need to ship a real heightmap.
- [OSMnx](https://github.com/gboeing/osmnx/blob/main/LICENSE.txt) is MIT-licensed for network analysis, which leaves the input data license unchanged.
  Study [MapGenerator](https://github.com/ProbableTrain/MapGenerator#license) for its staged editing workflow only (LGPL-3.0).
  Implement the generator independently and include no third-party source, exports or map imagery.

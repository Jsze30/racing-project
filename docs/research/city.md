# Coastal road network

Start with a port-to-headland drive that gives the player three ways home.
Keep real distances for braking, climbing and merging, then shorten repetitive blocks between districts.

## Routes

- Run a signalized boulevard along the quay past the ferry terminal and downtown grid, with loading streets behind the storefronts.
- Give through traffic a straight, twin-bore bypass under downtown with exits only at the ends, as on [Seattle’s SR 99](https://wsdot.wa.gov/construction-planning/search-projects/sr-99-tunnel).
- Cross the shipping channel from the port on a high bridge, follow the industrial island’s seawall and return to the headland over a low span across a marina inlet.
- Link the hillside switchbacks to both ends of downtown so a missed turn leads back to the water.

Align cranes, the bridge towers and a ridge beacon with the approaches to each fork.
Route trucks over the rail yard on a flyover like [Seattle’s port connection](https://wsdot.wa.gov/construction-planning/major-projects/alaskan-way-viaduct-replacement-program).
Place streetlights beyond the curb and keep bright shop signs out of the sightline to traffic signals.

## First playable dimensions

These are proposed game dimensions for right-hand traffic, rounded from US references.

| Road | Starting geometry | Basis |
| --- | --- | --- |
| Downtown | Two 3.05 m lanes, plus parking where needed | [NACTO urban lanes](https://nacto.org/publication/urban-street-design-guide/street-design-elements/lane-width/) |
| Quay arterial | 3.05 m inner and 3.35 m freight lane each way, plus a 3.2 m median that becomes a turn pocket, 16 m total before gutters | [NACTO truck routes](https://nacto.org/publication/urban-street-design-guide/street-design-elements/lane-width/) |
| Expressway | Two 3.66 m lanes each way, plus shoulders, widening at merges | [FHWA lane widths](https://www.fhwa.dot.gov/policy/23cpr/pdfs/pdf/23cpr.pdf#page=199) |
| Single-lane ramp | 4.3 m lane, 1.25 m inside and 2 m outside shoulders | [TxDOT table 15-4](https://www.txdot.gov/manuals/des/rdw/chapter-15-grade-separations-and-interchanges-/15-7-ramps---direct-connectors-.html) |
| Tunnel and underpass | Keep 5 m clear below fans, lights and signs, with 10 m between walls per two-lane bore | [FHWA tunnel manual](https://www.govinfo.gov/content/pkg/GOVPUB-TD2-PURL-gpo93381/pdf/GOVPUB-TD2-PURL-gpo93381.pdf#page=60) and [bridge clearance](https://www.fhwa.dot.gov/modiv/programs/intersta/docs/interchange_design_promptlist.pdf#page=6) |

The [Vincent Thomas Bridge](https://portoflosangeles.org/references/2026-news-releases/news_073026_vtb_mou) leaves about 56 m of vertical clearance for ships.
For a 60 m deck rise at 4% grade, reserve 1.5 km on each bank plus room to smooth the crest and foot before placing buildings.
Keep the largest container berths seaward of the bridge.

## Driving feel and visibility

- At 6% banking, start with radii of 150 m at 40 mph and 410 m at 60 mph from [TxDOT table 4-6](https://www.txdot.gov/manuals/des/rdw/chapter-4--basic-design-criteria/4-7-horizontal-alignment.html).
- On level ground, allow [107 m to exit](https://www.txdot.gov/manuals/des/rdw/chapter-15-grade-separations-and-interchanges-/15-7-ramps---direct-connectors-.html) from 60 to 40 mph and [168 m to accelerate](https://www.txdot.gov/manuals/des/rdw/chapter-4--basic-design-criteria/4-10-cross-sectional-elements.html) from 40 to 60 mph before a 92 m merge taper.
- Keep stopped traffic visible for [61 m at 30 mph and 174 m at 60 mph](https://www.txdot.gov/content/txdotoms/us/en/manuals/des/rdw/chapter-4--basic-design-criteria/4-11-sight-distance/4-11-1-stopping-sight-distance.html) on level roads, and reveal [complex urban forks about 390 m ahead at 60 mph](https://www.txdot.gov/content/txdotoms/us/en/manuals/des/rdw/chapter-4--basic-design-criteria/4-11-sight-distance/4-11-2-decision-sight-distance.html).
- A sustained 410 m radius bend needs 9.2 m clear inside the lane centerline for that 174 m view, so keep tight curves outside the tunnel.
- Check the lowest cockpit view and the leaning bike camera at night, then extend visibility for actual player speeds and wet braking.

## What to build

Author the routes and junctions by hand, then bake pavement, continuous collision, markings, lights and traffic paths from the same lane geometry in UE5.
Keep elevated crossings disconnected unless a ramp joins them.
Give each district two independent exits and connect turn lanes explicitly so traffic can recover from missed turns.
Ease changes in grade and bank across mesh seams so a bike never hits an invisible step.
Use these projects for ideas only and publish original code, geometry and materials.

| Reference | Useful idea | Constraint |
| --- | --- | --- |
| [Godot Road Generator](https://github.com/TheDuckCow/godot-road-generator) | Interpolate lane widths and shoulders between cross sections | Godot-specific, [MIT](https://github.com/TheDuckCow/godot-road-generator/blob/7cbefde04e57a84499c5d8ba636c9cb4fd7d22c0/LICENSE) requires notices for substantial copies |
| [scenariogeneration](https://github.com/pyoscx/scenariogeneration) | Parameterize junctions and lane links | Produces OpenDRIVE data, with [MPL 2.0](https://github.com/pyoscx/scenariogeneration/blob/464630081ee50c480261854118e31dcd6795d518/LICENSE) source obligations for distributed covered files |
| [libOpenDRIVE](https://github.com/pageldev/libOpenDRIVE) | Derive routing and meshes from the same road | [GPLv3](https://github.com/pageldev/libOpenDRIVE/blob/f26ea3665a725b53f0a13690b019796522220989/LICENSE) conflicts with [Unreal’s combination rules](https://www.unrealengine.com/eula/unreal) |

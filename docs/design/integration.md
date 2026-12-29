# Integration contract

## The two boundaries

The Racing Project uses Unreal Engine and C++.
All game rules and source geometry live in the standard C++20 portion of its game module, under `Source/Nightspan/Drive`.
The Unreal host owns engine types, presentation, player input, scene upload, asset authoring, hardware settings and packaging.
A development tool can run exactly the same fixed-step code, city builders and draw data for measurement and inspection without an editor.
It is never an Unreal performance result.

Use the UE desktop deferred renderer and a reproducible source-to-asset process.
Use no third-party engine binary, cooked game asset or hard dependency on a local Marketplace installation.
The project should load its own authored mesh sections and generated PBR materials.
Keep the authoring command out of the runtime module.

## Consistent coordinates

- Units are meters, kilograms, seconds and radians in the C++ library.
- Local X is forward, Y is right and Z is up, with the origin on the ground halfway between the two axle centers.
- Positive yaw turns toward positive Y, positive pitch raises the nose, positive roll lowers the right side.
- An asphalt contact has a road ID, cumulative station, signed offset positive to the right, grade and height.
  Never change height at an overpass without driving up or down the approach.
- Absolute coordinates are single precision inside the 6.4 km plan.
  An authored mesh vertex uses either world coordinates or vehicle-local coordinates as appropriate.
  Subtract the cell origin when uploading to the engine.
- Colors in the source geometry are sRGB hexadecimal RGB.
  Convert to linear once.
  Apply a separate radiance scale to emissive surfaces, independent roughness and metallic values, and world-scale repeating UVs.
- The sign atlas, material tiles, vehicle shapes, lane points, traffic signals and instruments have one owner per concept.
  A change in the simulation should require no duplicate edit in the rendering host.

## Build order

1. Freeze the shared API, district names, road dimensions and vehicle catalog.
2. Generate a deterministic connected graph and spatial index before producing any buildings.
3. Reserve parcels, collision, spawn poses and story landmarks.
4. Attach road mesh, facade, harbor, retail, signal and vehicle builders to that model.
5. Integrate fixed-rate controls, handling, contacts, traffic, route guidance, cameras and presentation.
6. Compile the editor, generate assets, package the game, drive, measure, repair and repeat.

## Quality gates

Every surface crossing needs a legal connection or a real height difference.
Every junction movement must have a continuous tire path.
Validate the exposed route choices, reset behavior, camera clearance, handling transients and nighttime legibility with actual frame captures and recorded inputs.
Keep configuration and game data in Git.
Keep disposable intermediates, caches, local credentials, temp captures and development binaries outside version control.

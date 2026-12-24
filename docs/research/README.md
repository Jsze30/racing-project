# Research index

## The decisions that matter

**Give the city a reason to exist.**
The harbor concentrates freight on one side and steep residential streets on the other.
Bridges, tunnels, transit hubs, sightlines and the freight bypass grow out of that geography.
Start with [geography](geography.md), [road design](city.md), [traffic](traffic.md) and [world streaming](streaming.md).

**Drive the suspension and the camera from the same forces.**
One fixed-step model must own speed, wheel motion, tire slip, pitch, roll, steering and bike lean.
The view can damp motion, but the body must respond before the camera follows.
See [handling](handling.md), [motorcycles](bikes.md), [vehicle design](vehicles.md) and [driver experience](experience.md).

**Spend detail where headlights reach.**
A road needs surface variation, drainage and seams as much as a skyline needs massing and recognizable landmarks.
Signs and active rooms need coherent occupancy and an actual light source.
See [architecture](architecture.md), [materials](materials.md) and [Mac rendering](rendering.md).

**Make low and high quality the same game.**
Use identical routes, controls, collision and simulation timing.
Scale the visibility range of detail, texture resolution, reflection method, shadow atlas, secondary lights and presentation resolution.
Treat the targets as provisional until measured on the two physical Macs.
See [distribution](release.md) for the difference between a development build and a public Mac download.

## Reuse

- Jolt, Chrono and PhysX inform the suspension, tire model and low-speed handling.
  Use independently written calculations with no dependency on a second engine physics solver.
- SUMO, CityFlow and CARLA inform car following and intersection control.
  Keep one road graph in the game and avoid a simulation server.
- Use an original fictional geography, original architecture and vehicles, and documented CC0 material sources.
  Give reusable assets a source, license and hash in the project.
- Keep Unreal Engine source, installer files, editor caches, credentials and licensed marketplace content out of the repository.
  Depend on Epic's installed tools and public APIs.

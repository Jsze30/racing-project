# Streaming a procedural city on Apple silicon

Keep one small startup map, the city's directed lane graph and a reusable mesh kit.
Build the city around the driver and give road collision priority over scenery.

## City layout

- Store district boundaries, arterial curves, lane connections, junctions, elevations and bridge or tunnel portals as versioned text.
  Use the same graph for surface geometry, traffic and streaming so a crossing connects only at an explicit junction.
  Stage text through [DirectoriesToAlwaysStageAsUFS](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Developer/DeveloperToolSettings/UProjectPackagingSettings) and include runtime-selected mesh kits in cook rules.
- Try 128 m square cells first and compare 256 m cells for fewer component registrations at the cost of larger upload bursts.
  Index each road span in every cell its bounds touch and keep its deck ID.
  Give each junction one owner and sample adjoining edges from shared positions, tangents, bank angles and cumulative distances to keep tires and markings continuous.
  Seed parcels by world seed, generator version and stable block ID so load order cannot reshape a street.
- Use [World Partition](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-in-unreal-engine) if authored landmark levels grow large.
  [UWorldPartitionStreamingSourceComponent::IsStreamingCompleted](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UWorldPartitionStreamingSourceCo-) covers that source's partition cells only.
  [Runtime PCG](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-pcg-generation-modes-in-unreal-engine) offers automatic generation and cleanup by radius for optional scenery.

## Runtime work

- Have one [UTickableWorldSubsystem](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UTickableWorldSubsystem) prioritize reachable road branches, nearby blocks, then distant skyline proxies.
  Keep a rear buffer for reversals and unload beyond a wider radius to prevent repeated rebuilds.
- Use [UE::Tasks::Launch](https://dev.epicgames.com/documentation/en-us/unreal-engine/tasks-systems-in-unreal-engine) for plain vertex, index and transform arrays and [RequestAsyncLoad](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/FStreamableManager/RequestAsyncLoad) for soft asset references.
  Cap queued bytes and register components in small batches on the game thread.
  Discard stale cell revisions and [release handles](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/FStreamableHandle/ReleaseHandle) when the last referencing cell unloads.
- Batch lamps, barriers and facade modules per cell, mesh, material and collision profile with [AddInstances](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UInstancedStaticMeshComponent/AddInstances) in local space.
  Use [per-instance data](https://dev.epicgames.com/documentation/en-us/unreal-engine/instanced-static-mesh-component-in-unreal-engine) for window light variation and reserve HISM for thousands of stationary copies where grouped LODs work.
- Prototype irregular ramps and junctions with experimental [UProceduralMeshComponent](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/ProceduralMeshComponent/UProceduralMeshComponent) and [CreateMeshSection](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/ProceduralMeshComponent/UProceduralMeshComponent/CreateMeshSection) with visual collision disabled.
  [UDynamicMeshComponent](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/GeometryFramework/UDynamicMeshComponent) supports partial buffer updates if roads need frequent edits.

## Keeping wheels on the road

- Prefer pre-cooked collision on reusable road pieces and simple barrier hulls.
  For unique grades, use a separate low-resolution [static triangle surface](https://dev.epicgames.com/documentation/en-us/unreal-engine/simple-versus-complex-collision-in-unreal-engine) with `bUseAsyncCooking` and keep vehicles on simple simulated shapes.
  [Cooking completion](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UBodySetup/CreatePhysicsMeshesAsync) alone does not guarantee a live physics body.
- Pin occupied spans and probe new decks at lane seams with [LineTraceComponent](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UPrimitiveComponent/LineTraceComponent) before switching collision.
  Confirm actual wheel queries hit the expected deck and elevation before releasing the previous surface.
  Prefetch every reachable exit by at least maximum speed times measured p99 request-to-contact latency plus stopping distance.
  If generation falls behind, shed decoration first and keep a pre-cooked road fallback available.
- [Epic's Mac requirements](https://dev.epicgames.com/documentation/en-us/unreal-engine/macos-development-requirements-for-unreal-engine) list 16 GB for development and beta Nanite support on M2 and newer.
  Start with conventional LODs and measure packaged builds on both Macs through a fast interchange, tunnel exit and immediate reversal.
  Record p99 frame times, late contacts and [live allocations](https://dev.epicgames.com/documentation/en-us/unreal-engine/memory-insights-in-unreal-engine) across repeated loops.
  The 8 GB M3 at 30 FPS and 48 GB M5 Pro at 60 FPS remain unverified targets.

## Public repository

Publish original generators, layout data and art, with Unreal installed separately under [Epic's EULA, sections 4 and 5](https://www.unrealengine.com/eula/unreal).
[Realtime Mesh Component Core](https://github.com/TriAxis-Games/RealtimeMeshComponent/blob/0ff4ff18f66a0b6258c1bd1f93be8999c7e07cff/README.md) offers runtime LODs and collision under [MIT](https://github.com/TriAxis-Games/RealtimeMeshComponent/blob/0ff4ff18f66a0b6258c1bd1f93be8999c7e07cff/LICENSE.txt), which requires retaining the notice in copies or substantial portions.
Spatial streaming belongs to Pro, so borrow the batching idea only and build the road scheduler in project code.

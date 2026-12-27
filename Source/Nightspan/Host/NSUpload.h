#pragma once
#include "Host/NSBackdrop.h"
#include "Host/NSPresentation.h"

struct FProcMeshVertex;
class UMaterialInstanceDynamic;

namespace night::host {
// Finished and changing meshes share the same winding and tangent basis.
void writeVertex(FProcMeshVertex& out, const Vertex& v, const FVector& origin);
void accumulateTangent(FProcMeshVertex& a, FProcMeshVertex& b, FProcMeshVertex& c);
void finishTangent(FProcMeshVertex& v);

// One material table per scene. Keep assets referenced from Unreal's GC.
class Upload {
public:
    virtual ~Upload() = default;
    // Set before the first road upload so all cells share the same two instances.
    virtual void setRoadWetness(float wetness = 1.f) = 0;
    virtual UProceduralMeshComponent* create(bool castShadow) = 0;
    virtual UNightspanBackdropComponent* createBackdrop(bool castShadow) = 0;
    virtual void set(UNightspanBackdropComponent* mesh, const PackedMesh& data) = 0;
    // The crowd on the walks. Its material reads from the two textures where everybody is and how they move.
    virtual void set(UNightspanBackdropComponent* mesh, const PackedMesh& crowd, UTexture2D* people, UTexture2D* poses) = 0;
    // The sheet of the bay, whose material the scene feeds with the waves.
    virtual UMaterialInstanceDynamic* setSea(UNightspanBackdropComponent* mesh, const PackedMesh& sheet) = 0;
    virtual void set(UProceduralMeshComponent* mesh, const Mesh& data, V3 origin = {},
                     UMaterialInterface* paint = nullptr) = 0;
    // Lets a part of a car fade: 0 is solid, 1 is gone. Thin parts have holes, so change over before the first one shows.
    virtual void fade(UProceduralMeshComponent* mesh, bool thin, float gone) = 0;
    // A fresh part stands for something else than in the last picture.
    virtual void place(UMeshComponent* mesh, const Frame& transform, bool fresh = false) = 0;
};
TUniquePtr<Upload> createUpload(AActor* owner);
} // namespace night::host

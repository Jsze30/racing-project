#pragma once
#include "Host/NSPresentation.h"

class UNightspanBackdropComponent;
struct FProcMeshVertex;

namespace night::host {
// The distant and moving mesh paths share the same winding and tangent basis.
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
    virtual UNightspanBackdropComponent* createBackdrop() = 0;
    virtual void set(UNightspanBackdropComponent* mesh, const Mesh& data, V3 origin) = 0;
    virtual void set(UProceduralMeshComponent* mesh, const Mesh& data, V3 origin = {},
                     UMaterialInterface* paint = nullptr) = 0;
    // A fresh part stands for something else than in the last picture.
    virtual void place(UProceduralMeshComponent* mesh, const Frame& transform, bool fresh = false) = 0;
};
TUniquePtr<Upload> createUpload(AActor* owner);
} // namespace night::host

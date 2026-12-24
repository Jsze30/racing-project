#pragma once
#include "Host/NSPresentation.h"

namespace night::host {
// One material table per scene. Keep assets referenced from Unreal's GC.
class Upload {
public:
    virtual ~Upload() = default;
    virtual UProceduralMeshComponent* create(bool castShadow) = 0;
    virtual void set(UProceduralMeshComponent* mesh, const Mesh& data, V3 origin = {},
                     UMaterialInterface* paint = nullptr) = 0;
    virtual void place(UProceduralMeshComponent* mesh, const Frame& transform) = 0;
};
TUniquePtr<Upload> createUpload(AActor* owner);
} // namespace night::host

#pragma once

#include "CoreMinimal.h"
#include "Components/MeshComponent.h"
#include "Drive/NSMesh.h"
#include "NSBackdrop.generated.h"

// A background block changes only when the local street meshes replace
// part of its silhouette. Keep the source compact for render-state rebuilds.
UCLASS(Transient)
class NIGHTSPAN_API UNightspanBackdropComponent final : public UMeshComponent
{
    GENERATED_BODY()

public:
    void Replace(const night::Mesh& data, night::V3 origin, TConstArrayView<UMaterialInterface*> materials);
    int32 GetNumMaterials() const override { return SurfaceSlots.Num(); }
    FBoxSphereBounds CalcBounds(const FTransform& transform) const override;
    FPrimitiveSceneProxy* CreateSceneProxy() override;
    void GetResourceSizeEx(FResourceSizeEx& size) override;

private:
    night::Mesh Geometry;
    TArray<int32> SurfaceSlots;
    FVector OriginMeters = FVector::ZeroVector;
    FBoxSphereBounds LocalBounds{ForceInit};
};

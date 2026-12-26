#pragma once

#include "CoreMinimal.h"
#include "Components/MeshComponent.h"
#include "Drive/NSMesh.h"
#include <span>
#include "NSBackdrop.generated.h"

namespace night::host {
// Finished vertex and index buffers. Pictures still being drawn share them with the component.
struct MeshBuffers;
using PackedMesh = TSharedPtr<MeshBuffers, ESPMode::ThreadSafe>;
// Meant for a worker thread. Empty without a triangle. A component can hide each part on its own.
// The last CLOSEUPS parts are full versions of as many parts before them.
PackedMesh pack(std::span<const Mesh> parts, V3 origin = {}, uint32 closeups = 0);
std::size_t residentBytes(const PackedMesh& mesh);
} // namespace night::host

// Shows a rigid mesh: a block of the skyline, a street tile or a part of a plane.
// The game thread hands over finished buffers and never touches a vertex.
UCLASS(Transient)
class NIGHTSPAN_API UNightspanBackdropComponent final : public UMeshComponent
{
    GENERATED_BODY()

public:
    void Replace(const night::host::PackedMesh& mesh, TConstArrayView<UMaterialInterface*> materials);
    // One bit per part.
    void Hide(uint32 parts);
    // Shows each closeup in its full version near the eye, and in its plain one further away.
    void Focus(const FVector& eye);
    int32 GetNumMaterials() const override { return OverrideMaterials.Num(); }
    FBoxSphereBounds CalcBounds(const FTransform& transform) const override;
    FPrimitiveSceneProxy* CreateSceneProxy() override;

private:
    void Refresh();

    night::host::PackedMesh Packed;
    uint32 Hidden = 0;
    FBoxSphereBounds LocalBounds{ForceInit};
};

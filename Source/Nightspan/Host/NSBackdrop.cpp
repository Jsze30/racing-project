#include "Host/NSBackdrop.h"

#include "Host/NSUpload.h"
#include "DynamicMeshBuilder.h"
#include "LocalVertexFactory.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "MaterialDomain.h"
#include "PrimitiveSceneProxy.h"
#include "SceneInterface.h"
#include "ProceduralMeshComponent.h"
#include "RawIndexBuffer.h"
#include "SceneManagement.h"
#include "StaticMeshResources.h"

namespace night::host {
namespace {

// One vertex factory and one set of Metal buffers per block. Each material
// gets a contiguous range of the index buffer, preserving its triangle order.
class BackdropProxy final : public FPrimitiveSceneProxy {
    FStaticMeshVertexBuffers vertices;
    FRawStaticIndexBuffer indices;
    FLocalVertexFactory factory;
    FMaterialRelevance relevance;
    TArray<FMeshBatch> batches;

public:
    BackdropProxy(const UNightspanBackdropComponent* component, const Mesh& data,
                  const FVector& origin, TConstArrayView<int32> slots)
        : FPrimitiveSceneProxy(component), indices(false),
          factory(GetScene().GetFeatureLevel(), "NightspanBackdrop"),
          relevance(component->GetMaterialRelevance(GetScene().GetShaderPlatform())) {
        EnableGPUSceneSupportFlags();
        constexpr int32 count = int32(Surface::Count);
        uint32 begin[count]{}, cursor[count]{};
        const auto slotAt = [&](uint32 i) { return int32(data.vertices[i].mat.surface); };
        for (auto index : data.indices) ++cursor[slotAt(index)];
        uint32 total = 0;
        for (int32 i = 0; i < count; ++i) {
            const uint32 size = cursor[i];
            begin[i] = cursor[i] = total;
            total += size;
        }

        const uint32 vertexCount = uint32(data.vertices.size());
        TArray<FProcMeshVertex> converted;
        converted.SetNum(vertexCount);
        for (uint32 i = 0; i < vertexCount; ++i) writeVertex(converted[i],data.vertices[i],origin);

        TArray<uint32> grouped;
        grouped.SetNumUninitialized(total);
        for (uint32 i = 0; i < total; i += 3) {
            const uint32 a = data.indices[i], b = data.indices[i+1], c = data.indices[i+2];
            accumulateTangent(converted[a],converted[b],converted[c]);
            uint32& next = cursor[slotAt(a)];
            grouped[next++] = a;
            grouped[next++] = c;
            grouped[next++] = b;
        }
        indices.SetIndices(grouped,EIndexBufferStride::AutoDetect);

        // In cooked builds the render resources can discard their staging
        // arrays after upload. The component owns the only persistent CPU copy.
        vertices.PositionVertexBuffer.Init(vertexCount,false);
        vertices.StaticMeshVertexBuffer.Init(vertexCount,3,false);
        vertices.ColorVertexBuffer.Init(vertexCount,false);
        for (uint32 i = 0; i < vertexCount; ++i) {
            auto& v = converted[i];
            finishTangent(v);
            FDynamicMeshVertex frame;
            frame.TangentX = FVector3f(v.Tangent.TangentX);
            frame.TangentZ = FVector3f(v.Normal);
            frame.TangentZ.Vector.W = v.Tangent.bFlipTangentY ? -127 : 127;
            vertices.PositionVertexBuffer.VertexPosition(i) = FVector3f(v.Position);
            vertices.StaticMeshVertexBuffer.SetVertexTangents(i,frame.TangentX.ToFVector3f(),
                                                              frame.GetTangentY(),frame.TangentZ.ToFVector3f());
            vertices.StaticMeshVertexBuffer.SetVertexUV(i,0,FVector2f(v.UV0));
            vertices.StaticMeshVertexBuffer.SetVertexUV(i,1,FVector2f(v.UV1));
            vertices.StaticMeshVertexBuffer.SetVertexUV(i,2,FVector2f(v.UV2));
            vertices.ColorVertexBuffer.VertexColor(i) = v.Color;
        }

        batches.Reserve(slots.Num());
        for (int32 i = 0; i < slots.Num(); ++i) {
            const int32 slot = slots[i];
            auto* material = component->GetMaterial(i);
            if (!material) material = UMaterial::GetDefaultMaterial(MD_Surface);
            auto& batch = batches.AddDefaulted_GetRef();
            batch.VertexFactory = &factory;
            batch.MaterialRenderProxy = material->GetRenderProxy();
            batch.Type = PT_TriangleList;
            batch.DepthPriorityGroup = SDPG_World;
            batch.LODIndex = 0;
            batch.CastShadow = false;
            batch.bCanApplyViewModeOverrides = false;
            auto& range = batch.Elements[0];
            range.IndexBuffer = &indices;
            range.FirstIndex = begin[slot];
            range.NumPrimitives = (cursor[slot]-begin[slot])/3;
            range.MinVertexIndex = vertexCount;
            range.MaxVertexIndex = 0;
            for (uint32 j = begin[slot]; j < cursor[slot]; ++j) {
                range.MinVertexIndex = FMath::Min(range.MinVertexIndex,grouped[j]);
                range.MaxVertexIndex = FMath::Max(range.MaxVertexIndex,grouped[j]);
            }
        }
    }

    void CreateRenderThreadResources(FRHICommandListBase& list) override {
        vertices.PositionVertexBuffer.InitResource(list);
        vertices.StaticMeshVertexBuffer.InitResource(list);
        vertices.ColorVertexBuffer.InitResource(list);
        indices.InitResource(list);
        FLocalVertexFactory::FDataType streams;
        vertices.InitComponentVF(&factory,0,false,streams);
        factory.SetData(list,streams);
        factory.InitResource(list);
    }

    void DestroyRenderThreadResources() override {
        factory.ReleaseResource();
        indices.ReleaseResource();
        vertices.ColorVertexBuffer.ReleaseResource();
        vertices.StaticMeshVertexBuffer.ReleaseResource();
        vertices.PositionVertexBuffer.ReleaseResource();
    }

    void DrawStaticElements(FStaticPrimitiveDrawInterface* draw) override {
        draw->ReserveMemoryForMeshes(batches.Num());
        for (auto& batch : batches) {
            batch.ReverseCulling = IsLocalToWorldDeterminantNegative();
            draw->DrawMesh(batch,1.f);
        }
    }

    FPrimitiveViewRelevance GetViewRelevance(const FSceneView* view) const override {
        FPrimitiveViewRelevance result;
        result.bDrawRelevance = IsShown(view);
        result.bStaticRelevance = true;
        result.bRenderInMainPass = ShouldRenderInMainPass();
        result.bRenderCustomDepth = ShouldRenderCustomDepth();
        result.bUsesLightingChannels = GetLightingChannelMask() != GetDefaultLightingChannelMask();
        relevance.SetPrimitiveViewRelevance(result);
        result.bVelocityRelevance = DrawsVelocity() && result.bOpaque && result.bRenderInMainPass;
        return result;
    }

    SIZE_T GetTypeHash() const override {
        static const uint8 identity = 0;
        return reinterpret_cast<SIZE_T>(&identity);
    }

    uint32 GetMemoryFootprint() const override {
        return uint32(sizeof(*this) + batches.GetAllocatedSize() + GetAllocatedSize());
    }

    bool CanBeOccluded() const override { return !relevance.bDisableDepthTest; }
};

} // namespace
} // namespace night::host

void UNightspanBackdropComponent::Replace(const night::Mesh& data, night::V3 origin,
                                          TConstArrayView<UMaterialInterface*> materials) {
    check(IsInGameThread());
    constexpr int32 count = int32(night::Surface::Count);
    if (!ensure(data.indices.size() <= MAX_int32 && data.vertices.size() <= MAX_int32
                && data.indices.size()%3 == 0 && materials.Num() == count)) return;
    const FVector base(origin.x,origin.y,origin.z);
    FBox box(ForceInit);
    bool used[count]{};
    for (const auto& v : data.vertices) {
        if (!ensure(int32(v.mat.surface) < count)) return;
        box += (FVector(v.p.x,v.p.y,v.p.z)-base)*100.;
    }
    for (size_t i = 0; i < data.indices.size(); i += 3) {
        const auto a = data.indices[i], b = data.indices[i+1], c = data.indices[i+2];
        if (!ensure(a < data.vertices.size() && b < data.vertices.size() && c < data.vertices.size())) return;
        const auto surface = data.vertices[a].mat.surface;
        if (!ensure(data.vertices[b].mat.surface == surface && data.vertices[c].mat.surface == surface)) return;
        used[int32(surface)] = true;
    }

    const int32 oldSlots = SurfaceSlots.Num();
    SurfaceSlots.Reset();
    for (int32 i = 0; i < count; ++i) {
        if (used[i]) SurfaceSlots.Add(i);
    }
    for (int32 i = 0; i < oldSlots || i < SurfaceSlots.Num(); ++i) {
        auto* material = SurfaceSlots.IsValidIndex(i) ? materials[SurfaceSlots[i]] : nullptr;
        if (GetMaterial(i) != material) SetMaterial(i,material);
    }

    // The scratch mesh in the streaming job is immediately reused. Never
    // retain its layout or transient spans, including on an empty update.
    Geometry = night::Mesh{data.vertices,data.indices};
    OriginMeters = base;
    LocalBounds = box.IsValid ? FBoxSphereBounds(box) : FBoxSphereBounds(ForceInit);
    SetWorldLocation(base*100.);
    UpdateBounds();
    MarkRenderStateDirty();
}

FBoxSphereBounds UNightspanBackdropComponent::CalcBounds(const FTransform& transform) const {
    FBoxSphereBounds result = LocalBounds.TransformBy(transform);
    result.BoxExtent *= BoundsScale;
    result.SphereRadius *= BoundsScale;
    return result;
}

FPrimitiveSceneProxy* UNightspanBackdropComponent::CreateSceneProxy() {
    if (Geometry.empty()) return nullptr;
    return new night::host::BackdropProxy(this,Geometry,OriginMeters,SurfaceSlots);
}

void UNightspanBackdropComponent::GetResourceSizeEx(FResourceSizeEx& size) {
    Super::GetResourceSizeEx(size);
    size.AddDedicatedSystemMemoryBytes(Geometry.bytes()+SurfaceSlots.GetAllocatedSize());
}

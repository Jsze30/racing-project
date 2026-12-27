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
#include "RenderingThread.h"
#include "SceneManagement.h"
#include "StaticMeshResources.h"

namespace night::host {

// One vertex factory and one set of Metal buffers per mesh. Each material
// gets a contiguous range of the index buffer, preserving its triangle order.
struct MeshBuffers {
    struct Range {
        int32 surface;
        uint32 part, first, count, low = MAX_uint32, high = 0;
    };
    FStaticMeshVertexBuffers vertices;
    FRawStaticIndexBuffer indices{false};
    FLocalVertexFactory factory{GMaxRHIFeatureLevel, "NightspanBackdrop"};
    TArray<Range> ranges; // By surface, then by part.
    TArray<FBox> bounds;  // One per part.
    uint32 closeups = 0;
    FVector origin;
    std::size_t bytes = 0;
    bool ready = false;

    void init(FRHICommandListBase& list) {
        if (ready) return;
        vertices.PositionVertexBuffer.InitResource(list);
        vertices.StaticMeshVertexBuffer.InitResource(list);
        vertices.ColorVertexBuffer.InitResource(list);
        indices.InitResource(list);
        FLocalVertexFactory::FDataType streams;
        vertices.InitComponentVF(&factory,0,false,streams);
        factory.SetData(list,streams);
        factory.InitResource(list);
        ready = true;
    }

    void release() {
        factory.ReleaseResource();
        indices.ReleaseResource();
        vertices.ColorVertexBuffer.ReleaseResource();
        vertices.StaticMeshVertexBuffer.ReleaseResource();
        vertices.PositionVertexBuffer.ReleaseResource();
    }
};

// The flat bay in the tiles only carries the light of the streets. What one sees there is the sheet of the sea.
static bool stillWater(const Vertex& v) { return v.mat.surface == Surface::Water && v.p.z == 0 && !v.mat.shelter; }

PackedMesh pack(std::span<const Mesh> parts, V3 origin, uint32 closeups) {
    constexpr uint32 count = uint32(Surface::Count);
    std::size_t vertexCount = 0, indexCount = 0;
    for (const Mesh& part : parts) {
        vertexCount += part.vertices.size();
        indexCount += part.indices.size();
    }
    if (!indexCount || !ensure(parts.size() <= 32 && vertexCount <= MAX_int32 && indexCount <= MAX_int32)) return nullptr;
    const uint32 partCount = uint32(parts.size());

    PackedMesh result(new MeshBuffers,[](MeshBuffers* mesh) {
        if (!mesh->ready) {
            delete mesh;
            return;
        }
        ENQUEUE_RENDER_COMMAND(NightspanReleaseMesh)([mesh](FRHICommandListBase&) {
            mesh->release();
            delete mesh;
        });
    });
    MeshBuffers& mesh = *result;
    mesh.origin = FVector(origin.x,origin.y,origin.z);
    mesh.closeups = closeups;

    TArray<FProcMeshVertex> converted;
    converted.SetNum(int32(vertexCount));
    TArray<uint32> cursor;
    cursor.SetNumZeroed(count*partCount);
    uint32 base = 0;
    for (uint32 part = 0; part < partCount; ++part) {
        const Mesh& data = parts[part];
        if (!ensure(data.indices.size()%3 == 0)) return nullptr;
        FBox& box = mesh.bounds.Emplace_GetRef(ForceInit);
        for (std::size_t i = 0; i < data.vertices.size(); ++i) {
            if (!ensure(uint32(data.vertices[i].mat.surface) < count)) return nullptr;
            writeVertex(converted[base+i],data.vertices[i],mesh.origin);
            box += converted[base+i].Position;
        }
        const auto still = [&](uint32 i) { return stillWater(data.vertices[i]); };
        for (std::size_t i = 0; i < data.indices.size(); i += 3) {
            const uint32 a = data.indices[i], b = data.indices[i+1], c = data.indices[i+2];
            if (!ensure(a < data.vertices.size() && b < data.vertices.size() && c < data.vertices.size())) return nullptr;
            if (still(a) && still(b) && still(c)) continue;
            const Surface surface = data.vertices[a].mat.surface;
            if (!ensure(data.vertices[b].mat.surface == surface && data.vertices[c].mat.surface == surface)) return nullptr;
            accumulateTangent(converted[base+a],converted[base+b],converted[base+c]);
            cursor[uint32(surface)*partCount + part] += 3;
        }
        base += uint32(data.vertices.size());
    }

    uint32 total = 0;
    for (int32 i = 0; i < cursor.Num(); ++i) {
        const uint32 size = cursor[i];
        cursor[i] = total;
        if (size) mesh.ranges.Add({int32(i/partCount),i%partCount,total,size});
        total += size;
    }
    TArray<uint32> grouped;
    grouped.SetNumUninitialized(total);
    base = 0;
    for (uint32 part = 0; part < partCount; ++part) {
        const Mesh& data = parts[part];
        for (std::size_t i = 0; i < data.indices.size(); i += 3) {
            if (stillWater(data.vertices[data.indices[i]]) && stillWater(data.vertices[data.indices[i+1]]) && stillWater(data.vertices[data.indices[i+2]])) continue;
            uint32& next = cursor[uint32(data.vertices[data.indices[i]].mat.surface)*partCount + part];
            // UE front faces use the opposite winding to Geo::face.
            grouped[next++] = base + data.indices[i];
            grouped[next++] = base + data.indices[i+2];
            grouped[next++] = base + data.indices[i+1];
        }
        base += uint32(data.vertices.size());
    }
    for (auto& range : mesh.ranges) {
        for (uint32 i = range.first; i < range.first+range.count; ++i) {
            range.low = FMath::Min(range.low,grouped[i]);
            range.high = FMath::Max(range.high,grouped[i]);
        }
    }
    mesh.indices.SetIndices(grouped,EIndexBufferStride::AutoDetect);

    // In cooked builds the render resources discard these arrays after upload,
    // which leaves the graphics card with the only copy.
    mesh.vertices.PositionVertexBuffer.Init(base,false);
    mesh.vertices.StaticMeshVertexBuffer.Init(base,3,false);
    mesh.vertices.ColorVertexBuffer.Init(base,false);
    for (uint32 i = 0; i < base; ++i) {
        auto& v = converted[i];
        finishTangent(v);
        FDynamicMeshVertex frame;
        frame.TangentX = FVector3f(v.Tangent.TangentX);
        frame.TangentZ = FVector3f(v.Normal);
        frame.TangentZ.Vector.W = v.Tangent.bFlipTangentY ? -127 : 127;
        mesh.vertices.PositionVertexBuffer.VertexPosition(i) = FVector3f(v.Position);
        mesh.vertices.StaticMeshVertexBuffer.SetVertexTangents(i,frame.TangentX.ToFVector3f(),
                                                               frame.GetTangentY(),frame.TangentZ.ToFVector3f());
        mesh.vertices.StaticMeshVertexBuffer.SetVertexUV(i,0,FVector2f(v.UV0));
        mesh.vertices.StaticMeshVertexBuffer.SetVertexUV(i,1,FVector2f(v.UV1));
        mesh.vertices.StaticMeshVertexBuffer.SetVertexUV(i,2,FVector2f(v.UV2));
        mesh.vertices.ColorVertexBuffer.VertexColor(i) = v.Color;
    }
    mesh.bytes = mesh.vertices.PositionVertexBuffer.GetAllocatedSize() + mesh.vertices.StaticMeshVertexBuffer.GetResourceSize()
               + mesh.vertices.ColorVertexBuffer.GetAllocatedSize() + mesh.indices.GetIndexDataSize();
    return result;
}

std::size_t residentBytes(const PackedMesh& mesh) {
    return mesh ? mesh->bytes : 0;
}

namespace {

class BackdropProxy final : public FPrimitiveSceneProxy {
    PackedMesh mesh;
    FMaterialRelevance relevance;
    TArray<FMeshBatch> batches;

public:
    BackdropProxy(const UNightspanBackdropComponent* component, const PackedMesh& source, uint32 hidden)
        : FPrimitiveSceneProxy(component), mesh(source),
          relevance(component->GetMaterialRelevance(GetScene().GetShaderPlatform())) {
        EnableGPUSceneSupportFlags();
        // A plane moves on without its draws being cached again.
        bStaticElementsAlwaysUseProxyPrimitiveUniformBuffer = true;
        int32 last = INDEX_NONE;
        for (const auto& range : mesh->ranges) {
            if (hidden >> range.part & 1) continue;
            // Neighboring parts share a draw.
            if (range.surface == last) {
                auto& drawn = batches.Last().Elements[0];
                if (drawn.FirstIndex + drawn.NumPrimitives*3 == range.first) {
                    drawn.NumPrimitives += range.count/3;
                    drawn.MinVertexIndex = FMath::Min(drawn.MinVertexIndex,range.low);
                    drawn.MaxVertexIndex = FMath::Max(drawn.MaxVertexIndex,range.high);
                    continue;
                }
            }
            last = range.surface;
            auto* material = component->GetMaterial(range.surface);
            if (!material) material = UMaterial::GetDefaultMaterial(MD_Surface);
            auto& batch = batches.AddDefaulted_GetRef();
            batch.VertexFactory = &mesh->factory;
            batch.MaterialRenderProxy = material->GetRenderProxy();
            batch.Type = PT_TriangleList;
            batch.DepthPriorityGroup = SDPG_World;
            batch.LODIndex = 0;
            // Glow and shade overlap, so they keep their order.
            batch.MeshIdInPrimitive = uint16(batches.Num()-1);
            batch.CastShadow = CastsDynamicShadow();
            batch.bCanApplyViewModeOverrides = false;
            auto& drawn = batch.Elements[0];
            drawn.IndexBuffer = &mesh->indices;
            drawn.FirstIndex = range.first;
            drawn.NumPrimitives = range.count/3;
            drawn.MinVertexIndex = range.low;
            drawn.MaxVertexIndex = range.high;
        }
    }

    void CreateRenderThreadResources(FRHICommandListBase& list) override { mesh->init(list); }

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
        result.bShadowRelevance = IsShadowCast(view);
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

void UNightspanBackdropComponent::Replace(const night::host::PackedMesh& mesh, TConstArrayView<UMaterialInterface*> materials) {
    check(IsInGameThread());
    Packed = mesh;
    if (Packed) {
        for (int32 i = 0; i < materials.Num(); ++i) {
            const bool used = Packed->ranges.ContainsByPredicate([i](const auto& range) { return range.surface == i; });
            auto* material = used ? materials[i] : nullptr;
            if (GetMaterial(i) != material) SetMaterial(i,material);
        }
        // Without a clean start a part that was not drawn would leave a smear from where it stood before.
        SetWorldLocation(Packed->origin*100.,false,nullptr,GetSceneProxy() ? ETeleportType::None : ETeleportType::TeleportPhysics);
    }
    Refresh();
}

void UNightspanBackdropComponent::Hide(uint32 parts) {
    if (Hidden == parts) return;
    Hidden = parts;
    Refresh();
}

void UNightspanBackdropComponent::Focus(const FVector& eye) {
    if (!Packed || !Packed->closeups) return Hide(0);
    const uint32 count = Packed->closeups, first = uint32(Packed->bounds.Num())-2*count;
    const FVector at = eye-Packed->origin*100.;
    uint32 parts = 0;
    for (uint32 i = first; i < first+count; ++i) {
        // Those already in full stay so for a few more meters.
        const bool full = Hidden >> i & 1;
        const bool close = Packed->bounds[i+count].ComputeSquaredDistanceToPoint(at) < FMath::Square(full ? 6400. : 6000.);
        parts |= 1u << (close ? i : i+count);
    }
    Hide(parts);
}

void UNightspanBackdropComponent::Refresh() {
    FBox box(ForceInit);
    for (int32 part = 0; Packed && part < Packed->bounds.Num(); ++part) {
        if (!(Hidden >> part & 1)) box += Packed->bounds[part];
    }
    LocalBounds = box.IsValid ? FBoxSphereBounds(box) : FBoxSphereBounds(ForceInit);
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
    if (!Packed || !Packed->ranges.ContainsByPredicate([this](const auto& range) { return !(Hidden >> range.part & 1); })) return nullptr;
    return new night::host::BackdropProxy(this,Packed,Hidden);
}

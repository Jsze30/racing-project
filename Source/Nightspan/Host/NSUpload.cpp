#include "Host/NSUpload.h"

#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "LocalVertexFactory.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "PSOPrecache.h"
#include "ProceduralMeshComponent.h"
#include "UObject/StrongObjectPtrTemplates.h"
#include "UObject/UObjectGlobals.h"

namespace night::host {
namespace {

constexpr int32 surfaceCount = static_cast<int32>(Surface::Count);
constexpr double centimetersPerMeter = 100.0;

FVector vector(V3 v) {
    return FVector(v.x, v.y, v.z);
}

} // namespace

void writeVertex(FProcMeshVertex& out, const Vertex& v, const FVector& origin) {
    out.Position = (vector(v.p) - origin) * centimetersPerMeter;
    out.Normal = vector(v.n);
    out.UV0 = FVector2D(v.uv.x, v.uv.y);
    out.UV1 = FVector2D(v.mat.rough, v.mat.metal);
    out.UV2 = FVector2D(v.mat.glow, v.mat.shelter / 255.f);
    out.UV3 = FVector2D::ZeroVector;
    const RGB rgb = v.mat.color;
    out.Color = FColor(uint8(rgb >> 16), uint8(rgb >> 8), uint8(rgb), 255);
    out.Tangent = FProcMeshTangent(FVector::ZeroVector, false);
}

void accumulateTangent(FProcMeshVertex& a, FProcMeshVertex& b, FProcMeshVertex& c) {
    const FVector2D uvB = b.UV0 - a.UV0;
    const FVector2D uvC = c.UV0 - a.UV0;
    const double det = uvB.X * uvC.Y - uvB.Y * uvC.X;
    if (FMath::Abs(det) < 1.e-16) return;

    // In source winding the normal points outwards, so mirrored UVs flip tangent Y.
    const FVector du = ((b.Position - a.Position) * uvC.Y - (c.Position - a.Position) * uvB.Y) / det;
    a.Tangent.TangentX += du;
    b.Tangent.TangentX += du;
    c.Tangent.TangentX += du;
    a.Tangent.bFlipTangentY = b.Tangent.bFlipTangentY = c.Tangent.bFlipTangentY = det < 0;
}

void finishTangent(FProcMeshVertex& v) {
    FVector& x = v.Tangent.TangentX;
    x -= v.Normal * FVector::DotProduct(v.Normal, x);
    if (!x.Normalize()) {
        // Solid-color caps can have a single UV for the entire face.
        const FVector axis = FMath::Abs(v.Normal.Z) < .9 ? FVector::UpVector : FVector::RightVector;
        x = FVector::CrossProduct(axis, v.Normal).GetSafeNormal();
    }
}

namespace {
class MeshUpload final : public Upload {
    AActor* owner;
    TStrongObjectPtr<UMaterialInterface> materials[surfaceCount];
    TStrongObjectPtr<UMaterialInterface> thins[surfaceCount]; // Of the surfaces on cars.
    TStrongObjectPtr<UMaterialInterface> walkers[surfaceCount]; // Of the surfaces on people.
    TStrongObjectPtr<UMaterialInterface> bay;
    float roadWetness = -1.f;
    TArray<int32> localIndex;
    FProcMeshSection staging;

public:
    explicit MeshUpload(AActor* actor) : owner(actor) {
        check(IsInGameThread() && owner);
        // On a new Mac every shader is built before its first use. Unreal prepares
        // those of its own meshes. Ask for ours, or their first sight stops the picture.
        FPSOPrecacheParams use;
        use.SetMobility(EComponentMobility::Movable);
        use.bStaticLighting = false;
        use.bAffectDynamicIndirectLighting = false;
        const FVertexFactoryType* factory = &FLocalVertexFactory::StaticType;
        TArray<FMaterialPSOPrecacheRequestID> requests;
        for (int32 i = 0; i < surfaceCount; ++i) {
            const FString path = FString::Printf(TEXT("/Game/Generated/M_NS_%d.M_NS_%d"), i, i);
            materials[i].Reset(LoadObject<UMaterialInterface>(nullptr, *path));
            if (!materials[i]) {
                UE_LOG(LogTemp, Error, TEXT("Missing Nightspan surface material %s"), *path);
                continue;
            }
            materials[i]->PrecachePSOs(MakeArrayView(&factory, 1), use, EPSOPrecachePriority::High, requests);
            const auto variant = [&](const TCHAR* name, TStrongObjectPtr<UMaterialInterface>& out) {
                const FString asset = FString::Printf(TEXT("/Game/Generated/M_NS_%s_%d"), name, i);
                if (!FPackageName::DoesPackageExist(asset)) return;
                out.Reset(LoadObject<UMaterialInterface>(nullptr, *asset));
                if (out) out->PrecachePSOs(MakeArrayView(&factory, 1), use, EPSOPrecachePriority::High, requests);
            };
            variant(TEXT("Thin"), thins[i]);
            variant(TEXT("Walk"), walkers[i]);
        }
        bay.Reset(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Generated/M_NS_Sea.M_NS_Sea")));
        if (bay) bay->PrecachePSOs(MakeArrayView(&factory, 1), use, EPSOPrecachePriority::High, requests);
    }

    void setRoadWetness(float wetness) override {
        check(IsInGameThread());
        if (wetness == roadWetness) return;
        static const FName parameter(TEXT("RoadWetness"));
        for (Surface surface : {Surface::Asphalt, Surface::Marking, Surface::Concrete, Surface::Wall}) {
            auto& material = materials[int32(surface)];
            if (!material) continue;
            auto* instance = Cast<UMaterialInstanceDynamic>(material.Get());
            if (!instance) {
                instance = UMaterialInstanceDynamic::Create(material.Get(), owner);
                if (!ensure(instance)) continue;
                material.Reset(instance);
            }
            instance->SetScalarParameterValue(parameter, wetness);
        }
        roadWetness = wetness;
    }

    template <class Component>
    Component* createMesh(bool castShadow) {
        check(IsInGameThread());
        auto* mesh = NewObject<Component>(owner, NAME_None, RF_Transient);
        mesh->SetMobility(EComponentMobility::Movable);
        mesh->SetAbsolute(true, true, true);
        mesh->SetCanEverAffectNavigation(false);
        mesh->SetGenerateOverlapEvents(false);
        mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
        mesh->SetCastShadow(castShadow);
        mesh->RegisterComponent();
        return mesh;
    }

    UProceduralMeshComponent* create(bool castShadow) override {
        return createMesh<UProceduralMeshComponent>(castShadow);
    }

    UNightspanBackdropComponent* createBackdrop(bool castShadow) override {
        return createMesh<UNightspanBackdropComponent>(castShadow);
    }

    void set(UNightspanBackdropComponent* mesh, const PackedMesh& data) override {
        UMaterialInterface* surfaces[surfaceCount];
        for (int32 i = 0; i < surfaceCount; ++i) surfaces[i] = materials[i].Get();
        mesh->Replace(data,surfaces);
    }

    void set(UNightspanBackdropComponent* mesh, const PackedMesh& crowd, UTexture2D* people, UTexture2D* poses) override {
        UMaterialInterface* surfaces[surfaceCount]{};
        for (int32 i = 0; i < surfaceCount; ++i) {
            if (!walkers[i]) continue;
            auto* instance = UMaterialInstanceDynamic::Create(walkers[i].Get(), owner);
            instance->SetTextureParameterValue(TEXT("People"), people);
            instance->SetTextureParameterValue(TEXT("Poses"), poses);
            surfaces[i] = instance;
        }
        mesh->Replace(crowd,surfaces);
    }

    UMaterialInstanceDynamic* setSea(UNightspanBackdropComponent* mesh, const PackedMesh& sheet) override {
        auto* instance = bay ? UMaterialInstanceDynamic::Create(bay.Get(), owner) : nullptr;
        UMaterialInterface* surfaces[surfaceCount]{};
        surfaces[int32(Surface::Water)] = instance ? static_cast<UMaterialInterface*>(instance) : materials[int32(Surface::Water)].Get(); // Without its own look the bay lies flat, as it used to.
        mesh->Replace(sheet,surfaces);
        return instance;
    }

    void set(UProceduralMeshComponent* mesh, const Mesh& data, V3 origin, UMaterialInterface* paint) override {
        check(IsInGameThread());
        const FVector base = vector(origin);
        const FTransform transform(base * centimetersPerMeter);
        if (data.empty()) {
            if (mesh->GetNumSections()) mesh->ClearAllMeshSections();
            mesh->SetWorldTransform(transform);
            return;
        }

        const auto& vertices = data.vertices;
        const auto& indices = data.indices;
        if (!ensure(vertices.size() <= MAX_int32 && indices.size() <= MAX_int32 && indices.size() % 3 == 0)) return;
        const int32 vertexCount = static_cast<int32>(vertices.size());
        const int32 indexCount = static_cast<int32>(indices.size());
        int32 vertexCounts[surfaceCount]{};
        int32 indexCounts[surfaceCount]{};
        localIndex.SetNumUninitialized(vertexCount, EAllowShrinking::No);
        for (int32 i = 0; i < vertexCount; ++i) {
            const int32 slot = static_cast<int32>(vertices[i].mat.surface);
            if (!ensure(slot < surfaceCount)) return;
            localIndex[i] = vertexCounts[slot]++;
        }
        for (int32 i = 0; i < indexCount; i += 3) {
            const uint32 a = indices[i], b = indices[i + 1], c = indices[i + 2];
            if (!ensure(a < vertices.size() && b < vertices.size() && c < vertices.size())) return;
            const Surface surface = vertices[a].mat.surface;
            if (!ensure(vertices[b].mat.surface == surface && vertices[c].mat.surface == surface)) return;
            indexCounts[static_cast<int32>(surface)] += 3;
        }

        // Grow before borrowing section pointers. A resize invalidates all of them.
        int32 count = mesh->GetNumSections();
        if (!ensure(count <= surfaceCount)) return;
        for (int32 i = surfaceCount - 1; i >= count; --i) {
            if (indexCounts[i]) {
                mesh->SetProcMeshSection(i, FProcMeshSection{});
                count = i + 1;
                break;
            }
        }

        // Write large buffers in place. Publish the smallest (often empty) section
        // through PMC once at the end to refresh aggregate bounds and the render proxy.
        int32 publish = 0;
        for (int32 i = 1; i < count; ++i) {
            if (vertexCounts[i] < vertexCounts[publish]) publish = i;
        }
        FProcMeshSection* sections[surfaceCount]{};
        uint32* nextIndex[surfaceCount]{};
        for (int32 i = 0; i < count; ++i) {
            FProcMeshSection& section = i == publish ? staging : *mesh->GetProcMeshSection(i);
            section.SectionLocalBox.Init();
            section.bEnableCollision = false;
            section.bSectionVisible = true;
            section.ProcVertexBuffer.SetNum(indexCounts[i] ? vertexCounts[i] : 0);
            section.ProcIndexBuffer.SetNumUninitialized(indexCounts[i]);
            if (!indexCounts[i]) continue;
            sections[i] = &section;
            nextIndex[i] = section.ProcIndexBuffer.GetData();
        }
        for (int32 i = 0; i < vertexCount; ++i) {
            const Vertex& v = vertices[i];
            auto* section = sections[static_cast<int32>(v.mat.surface)];
            if (!section) continue;
            auto& out = section->ProcVertexBuffer[localIndex[i]];
            writeVertex(out, v, base);
            section->SectionLocalBox += out.Position;
        }
        for (int32 i = 0; i < indexCount; i += 3) {
            const int32 slot = static_cast<int32>(vertices[indices[i]].mat.surface);
            const int32 a = localIndex[indices[i]];
            const int32 b = localIndex[indices[i + 1]];
            const int32 c = localIndex[indices[i + 2]];
            auto& buffer = sections[slot]->ProcVertexBuffer;
            accumulateTangent(buffer[a], buffer[b], buffer[c]);
            // UE front faces use the opposite winding to Geo::face.
            uint32*& out = nextIndex[slot];
            *out++ = a;
            *out++ = c;
            *out++ = b;
        }
        for (int32 i = 0; i < count; ++i) {
            if (!sections[i]) continue;
            for (auto& v : sections[i]->ProcVertexBuffer) finishTangent(v);
            auto* material = i == int32(Surface::Paint) && paint ? paint : materials[i].Get();
            if (mesh->GetMaterial(i) != material) mesh->SetMaterial(i, material);
        }
        mesh->SetWorldTransform(transform);
        mesh->SetProcMeshSection(publish, staging);
    }

    void fade(UMeshComponent* mesh, bool thin, float gone) override {
        const int32 count=std::min(mesh->GetNumMaterials(),int32(surfaceCount));
        for (int32 i = 0; i < count; ++i) {
            if (!thins[i] || !mesh->GetMaterial(i)) continue;
            auto* material = (thin ? thins : materials)[i].Get();
            if (mesh->GetMaterial(i) != material) mesh->SetMaterial(i, material);
        }
        mesh->SetCustomPrimitiveDataFloat(0, gone);
    }

    void place(UMeshComponent* mesh, const Frame& frame, bool fresh) override {
        check(IsInGameThread());
        // Unreal remembers where a hidden part was. Without a clean start it returns with a smear from there.
        const bool jump = fresh || !mesh->GetSceneProxy();
        mesh->SetWorldTransform(FTransform(vector(frame.x), vector(frame.y), vector(frame.z),
                                           vector(frame.origin) * centimetersPerMeter),
                                false, nullptr, jump ? ETeleportType::TeleportPhysics : ETeleportType::None);
    }
};

} // namespace

TUniquePtr<Upload> createUpload(AActor* owner) {
    return MakeUnique<MeshUpload>(owner);
}

} // namespace night::host

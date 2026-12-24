#include "AuthorCityCommandlet.h"

#include "../Nightspan/Drive/NSMesh.h"
#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMax.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNormalize.h"
#include "Materials/MaterialExpressionPanner.h"
#include "Materials/MaterialExpressionPower.h"
#include "Materials/MaterialExpressionReflectionVectorWS.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureSampleParameterCube.h"
#include "Materials/MaterialExpressionUtils.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

DEFINE_LOG_CATEGORY_STATIC(LogAuthorCity, Log, All);

namespace {
using night::Surface;
using Editor = UMaterialEditingLibrary;
using Expr = UMaterialExpression;

// Linear reflectance and roughness statistics are for the supplied tiles.
// Keep the authored tint and UV1 values in control as mips average out.
struct TileRecipe {
    Surface Slot;
    const TCHAR* Stem;
    float ColorGain;
    float ColorFloor;
    float MeanRoughness;
    float RoughnessGain;
    float NormalStrength;
};

constexpr TileRecipe Tiles[] = {
    {Surface::Asphalt,  TEXT("Asphalt"),  1.88f, .012f, .671f,  .57f,  .31f},
    {Surface::Concrete, TEXT("Concrete"), 1.18f, .08f,  .495f,  .65f,  .66f},
    {Surface::FacadeA,  TEXT("FacadeA"),  1.15f, .012f, .343f,  .91f,  .86f},
    {Surface::FacadeB,  TEXT("FacadeB"),  1.30f, .024f, .131f, 1.08f,  .72f},
    {Surface::Metal,    TEXT("Metal"),    3.15f, .20f,  .266f, 1.30f,  .66f},
    {Surface::Marking,  TEXT("Marking"),   .57f, .47f,  .506f, 1.25f,  .46f}
};

constexpr float InkThreshold = .36f;

template<class T>
T* OpenAsset(const FString& Name) {
    const FString Path = TEXT("/Game/Generated/") + Name;
    if (FPackageName::DoesPackageExist(Path)) {
        UPackage* Package = LoadPackage(nullptr, *Path, LOAD_None);
        if (Package) {
            Package->FullyLoad();
            if (T* Asset = FindObject<T>(Package, *Name)) return Asset;
        }
        UE_LOG(LogAuthorCity, Error, TEXT("Cannot reopen %s as %s"), *Path, *T::StaticClass()->GetName());
        return nullptr;
    }

    UPackage* Package = CreatePackage(*Path);
    if (!Package) {
        UE_LOG(LogAuthorCity, Error, TEXT("Cannot create package %s"), *Path);
        return nullptr;
    }
    T* Asset = NewObject<T>(Package, FName(*Name), RF_Public | RF_Standalone | RF_Transactional);
    FAssetRegistryModule::AssetCreated(Asset);
    return Asset;
}

bool SaveAsset(UObject* Asset) {
    UPackage* Package = Asset->GetOutermost();
    Package->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const FString Filename = FPackageName::LongPackageNameToFilename(
        Package->GetName(), FPackageName::GetAssetPackageExtension());
    if (!UPackage::SavePackage(Package, Asset, *Filename, Args)) {
        UE_LOG(LogAuthorCity, Error, TEXT("Failed to save %s"), *Filename);
        return false;
    }
    UE_LOG(LogAuthorCity, Display, TEXT("Saved %s"), *Package->GetName());
    return true;
}

UTexture2D* ImportTexture(const FString& Name, TextureCompressionSettings Compression, bool Atlas = false) {
    const bool Foliage = Name == TEXT("Foliage");
    const bool Sheet = Atlas || Foliage || Name == TEXT("Campaigns") || Name == TEXT("Interiors");
    const FString File = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("SourceArt"),
        Atlas ? TEXT("Type") : TEXT("Surfaces"), Name + (Sheet ? TEXT(".png") : TEXT(".jpg")));
    TArray<uint8> Bytes;
    FImage Image;
    if (!FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.IsEmpty() ||
        !FImageUtils::DecompressImage(Bytes.GetData(), Bytes.Num(), Image) ||
        Image.NumSlices != 1 || Image.SizeX <= 0 || Image.SizeY <= 0 ||
        (Atlas && (Image.SizeX != 16 * 64 || Image.SizeY != 8 * 96))) {
        UE_LOG(LogAuthorCity, Error, TEXT("Invalid or missing source image %s"), *File);
        return nullptr;
    }

    // Copy the encoded bytes. Only the color sampler should decode sRGB.
    const bool Gray = Compression == TC_Grayscale;
    Image.GammaSpace = EGammaSpace::Linear;
    Image.ChangeFormat(Gray ? ERawImageFormat::G8 : ERawImageFormat::BGRA8, EGammaSpace::Linear);
    UTexture2D* Texture = OpenAsset<UTexture2D>(TEXT("T_NS_") + Name);
    if (!Texture) return nullptr;
    if (Texture->IsCompiling()) Texture->BlockOnAnyAsyncBuild();
    Texture->PreEditChange(nullptr);
    Texture->Source.Init(Image.SizeX, Image.SizeY, 1, 1, Gray ? TSF_G8 : TSF_BGRA8, Image.RawData.GetData());
    Texture->CompressionSettings = Compression;
    Texture->SRGB = Compression == TC_Default;
    Texture->bFlipGreenChannel = false; // The source normals are already DirectX.
    Texture->AddressX = Sheet ? TA_Clamp : TA_Wrap;
    Texture->AddressY = Sheet ? TA_Clamp : TA_Wrap;
    Texture->LODGroup = Compression == TC_Normalmap ? TEXTUREGROUP_WorldNormalMap : TEXTUREGROUP_World;
    Texture->MipGenSettings = TMGS_SimpleAverage;
    // Preserve normalized atlas coordinates through the full mip chain.
    if (Sheet) Texture->PowerOfTwoMode = ETexturePowerOfTwoSetting::StretchToPowerOfTwo;
    if (Atlas || Foliage) {
        Texture->NeverStream = true;
        Texture->bDoScaleMipsForAlphaCoverage = true;
        Texture->AlphaCoverageThresholds = Foliage ? FVector4(0, 0, 0, InkThreshold) : FVector4(InkThreshold, 0, 0, 0);
    }
    Texture->PostEditChange();
    return Texture;
}

class MaterialGraph {
    UMaterial* Material;
    bool Connected = true;

public:
    explicit MaterialGraph(UMaterial* Target) : Material(Target) {}

    template<class T>
    T* Node() {
        return CastChecked<T>(Editor::CreateMaterialExpression(Material, T::StaticClass(), 0, 0));
    }

    void Output(EMaterialProperty Property, Expr* Value, const TCHAR* Pin = TEXT("")) {
        if (!Editor::ConnectMaterialProperty(Value, Pin, Property)) {
            UE_LOG(LogAuthorCity, Error, TEXT("%s could not connect material property %d"),
                   *Material->GetName(), int32(Property));
            Connected = false;
        }
    }

    Expr* UV(int32 Index, float U = 1, float V = 1) {
        auto* Coord = Node<UMaterialExpressionTextureCoordinate>();
        Coord->CoordinateIndex = Index;
        Coord->UTiling = U;
        Coord->VTiling = V;
        return Coord;
    }

    Expr* Channel(Expr* Source, bool Green = false) {
        auto* Mask = Node<UMaterialExpressionComponentMask>();
        Mask->Input.Connect(0, Source);
        Mask->R = !Green;
        Mask->G = Green;
        Mask->B = Mask->A = false;
        return Mask;
    }

    UMaterialExpressionTextureSample* Sample(UTexture2D* Texture, Expr* Coord) {
        auto* Tex = Node<UMaterialExpressionTextureSample>();
        Tex->Texture = Texture;
        Tex->Coordinates.Connect(0, Coord);
        Tex->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Texture);
        return Tex;
    }

    Expr* Scale(Expr* A, float Factor) {
        auto* Product = Node<UMaterialExpressionMultiply>();
        Product->A.Connect(0, A);
        Product->ConstB = Factor;
        return Product;
    }

    Expr* Multiply(Expr* A, Expr* B) {
        auto* Product = Node<UMaterialExpressionMultiply>();
        Product->A.Connect(0, A);
        Product->B.Connect(0, B);
        return Product;
    }

    Expr* Offset(Expr* A, float Bias) {
        auto* Sum = Node<UMaterialExpressionAdd>();
        Sum->A.Connect(0, A);
        Sum->ConstB = Bias;
        return Sum;
    }

    Expr* Add(Expr* A, Expr* B) {
        auto* Sum = Node<UMaterialExpressionAdd>();
        Sum->A.Connect(0, A);
        Sum->B.Connect(0, B);
        return Sum;
    }

    Expr* Saturate(Expr* Value) {
        auto* Clamp = Node<UMaterialExpressionSaturate>();
        Clamp->Input.Connect(0, Value);
        return Clamp;
    }

    Expr* AtLeast(Expr* Value, float Minimum) {
        auto* Bound = Node<UMaterialExpressionMax>();
        Bound->A.Connect(0, Value);
        Bound->ConstB = Minimum;
        return Bound;
    }

    Expr* Normal(Expr* Detail, float Strength, Expr* Modulation = nullptr) {
        auto* Flat = Node<UMaterialExpressionConstant3Vector>();
        Flat->Constant = FLinearColor(0, 0, 1);
        auto* Blend = Node<UMaterialExpressionLinearInterpolate>();
        Blend->A.Connect(0, Flat);
        Blend->B.Connect(0, Detail);
        if (Modulation) Blend->Alpha.Connect(0, Scale(Modulation, Strength));
        else Blend->ConstAlpha = Strength;
        auto* Unit = Node<UMaterialExpressionNormalize>();
        Unit->VectorInput.Connect(0, Blend);
        return Unit;
    }

    Expr* Waves(UTexture2D* Detail) {
        // Stretch two different frequencies along the harbor and drift them out of phase.
        auto Layer = [&](float U, float V, float Speed) {
            auto* Pan = Node<UMaterialExpressionPanner>();
            Pan->Coordinate.Connect(0, UV(0, U, V));
            Pan->SpeedY = Speed;
            Pan->bFractionalPart = true;
            return Sample(Detail, Pan);
        };
        Expr* Long = Layer(.045f, .19f, .004f);
        Expr* Short = Layer(.12f, .41f, -.007f);
        return Normal(Add(Scale(Long, .65f), Scale(Short, .35f)), .45f);
    }

    bool Finish() {
        if (!Connected) return false;
        Editor::LayoutMaterialExpressions(Material);
        const TArray<FString> Errors = Editor::RecompileMaterial(Material);
        for (const FString& Error : Errors) {
            UE_LOG(LogAuthorCity, Error, TEXT("%s: %s"), *Material->GetName(), *Error);
        }
        return Errors.IsEmpty();
    }
};

bool BuildMaterial(UMaterial* Material, Surface Slot, const TMap<FString, UTexture2D*>& Textures) {
    const bool Letters = Slot == Surface::Letters;
    const bool Foliage = Slot == Surface::Foliage;
    const bool Spill = Slot == Surface::Spill;
    const bool Sky = Slot == Surface::Sky;
    const bool Campaign = Slot == Surface::Campaign;
    const bool Shade = Slot == Surface::Shade;
    const bool Unlit = Letters || Spill || Sky || Campaign || Shade;

    Material->PreEditChange(nullptr);
    Editor::DeleteAllMaterialExpressions(Material);
    Material->TwoSided = true;
    Material->BlendMode = Letters || Foliage ? BLEND_Masked : Spill ? BLEND_Additive :
                          Shade ? BLEND_Translucent : BLEND_Opaque;
    Material->bIsSky = Sky;
    Material->SetShadingModel(Unlit ? MSM_Unlit : Foliage ? MSM_TwoSidedFoliage :
                              Slot == Surface::Paint ? MSM_ClearCoat : MSM_DefaultLit);
    Material->OpacityMaskClipValue = InkThreshold;

    MaterialGraph G(Material);
    auto* Tint = G.Node<UMaterialExpressionPower>();
    Tint->Base.Connect(0, G.Node<UMaterialExpressionVertexColor>());
    Tint->ConstExponent = 2.2f;
    Expr* Intensity = G.Channel(G.UV(2));
    if (Letters) {
        auto* Mask = G.Sample(Textures.FindChecked(TEXT("Letters")), G.UV(0));
        Mask->MipValueMode = TMVM_MipBias;
        Mask->ConstMipValue = -1;
        G.Output(MP_OpacityMask, G.Channel(Mask));
        // Painted labels and license plates have no lamp of their own.
        Intensity = G.AtLeast(G.Scale(Intensity, 2.4f), 1.1f);
    } else if (Slot == Surface::Plain) {
        Intensity = G.Scale(Intensity, 3.6f);
    } else if (Slot == Surface::FacadeA || Slot == Surface::FacadeB || Campaign) {
        Intensity = G.Scale(Intensity, 2.2f);
    }
    Expr* Emission = G.Multiply(Tint, Intensity);
    if (Campaign)
        Emission = G.Multiply(Emission, G.Sample(Textures.FindChecked(TEXT("Campaigns")), G.UV(0)));
    if (Shade) G.Output(MP_Opacity, G.Saturate(Intensity));
    if (!Unlit) {
        Expr* Finish = G.UV(1);
        Expr* Roughness = G.Channel(Finish);
        Expr* Metallic = G.Channel(Finish, true);
        Expr* Base = Tint;
        if (Foliage) {
            auto* Bough = G.Sample(Textures.FindChecked(TEXT("Foliage")), G.UV(0));
            G.Output(MP_OpacityMask, Bough, TEXT("A"));
            Base = G.Multiply(Bough, Tint);
            G.Output(MP_SubsurfaceColor, G.Scale(Base, .65f));
            Emission = G.Multiply(Base, Intensity);
        }
        if (Slot == Surface::Interior) {
            Expr* Room = G.Sample(Textures.FindChecked(TEXT("Interiors")), G.UV(0));
            Emission = G.Multiply(Emission, G.Scale(Room, 2.8f));
            Base = G.Multiply(G.Scale(Room, .30f), Tint);
        }

        for (const TileRecipe& Tile : Tiles) {
            if (Slot != Tile.Slot) continue;
            const FString Stem(Tile.Stem);
            Expr* Coord = G.UV(0);
            Expr* Color = G.Sample(Textures.FindChecked(Stem + TEXT("_Color")), Coord);
            Expr* Normal = G.Sample(Textures.FindChecked(Stem + TEXT("_Normal")), Coord);
            UTexture2D* RoughTile = Textures.FindChecked(Stem + TEXT("_Roughness"));
            Expr* Grain = G.Channel(G.Sample(RoughTile, Coord));
            Base = G.Saturate(G.Multiply(Tint, G.Offset(G.Scale(Color, Tile.ColorGain), Tile.ColorFloor)));
            Roughness = G.Add(Roughness, G.Scale(G.Offset(Grain, -Tile.MeanRoughness), Tile.RoughnessGain));

            Expr* Relief = nullptr;
            if (Slot == Surface::Asphalt) {
                // The base projection repeats every 4 m. Pooling repeats every 64 by 32 m,
                // preserving continuity at 128 m cell boundaries even with local UVs.
                auto* Runoff = G.Sample(RoughTile, G.UV(0, 1.f / 16, 1.f / 8));
                Runoff->MipValueMode = TMVM_MipBias;
                Runoff->ConstMipValue = 4;
                Expr* Pool = G.Saturate(G.Scale(G.Offset(G.Channel(Runoff), -.72f), -10.f));
                Roughness = G.AtLeast(G.Add(G.Offset(Roughness, -.095f), G.Scale(Pool, -.165f)), .12f);
                Relief = G.Offset(G.Scale(Pool, -.60f), 1.f);
                Base = G.Multiply(Base, G.Offset(G.Scale(Pool, -.21f), 1.f));
            } else if (Slot == Surface::FacadeA) {
                // The apartment tile has dark glossy panes set into pale rough masonry.
                Expr* Panes = G.Saturate(G.Scale(G.Offset(Grain, -.42f), -3.5f));
                Emission = G.Multiply(Emission, G.Multiply(Panes, G.Saturate(G.Scale(Color, 8.f))));
            } else if (Slot == Surface::FacadeB) {
                // Keep the occupied office windows in the albedo through the mip chain.
                Emission = G.Multiply(Emission, G.Scale(Color, 2.1f));
            }
            G.Output(MP_Normal, G.Normal(Normal, Tile.NormalStrength, Relief));
            break;
        }
        if (Slot == Surface::Water) {
            G.Output(MP_Normal, G.Waves(Textures.FindChecked(TEXT("Asphalt_Normal"))));
        }
        if (Slot == Surface::Paint) {
            G.Output(MP_CustomData0, G.Offset(G.Scale(Metallic, .1f), .62f));
            G.Output(MP_CustomData1, G.Scale(Roughness, .55f));
        }
        // The near-field probe is bound only on the driver's exterior.
        // Its highlight fades at normal incidence, broadening across the flanks.
        if (Slot == Surface::Paint || Slot == Surface::Glass) {
            auto* Environment = G.Node<UMaterialExpressionTextureSampleParameterCube>();
            Environment->ParameterName = TEXT("StreetReflection");
            Environment->Texture = LoadObject<UTextureCube>(nullptr,TEXT("/Engine/EngineResources/DefaultTextureCube.DefaultTextureCube"));
            if (!Environment->Texture) return false;
            Environment->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Environment->Texture);
            Environment->Coordinates.Connect(0,G.Node<UMaterialExpressionReflectionVectorWS>());
            auto* Strength = G.Node<UMaterialExpressionScalarParameter>();
            Strength->ParameterName = TEXT("StreetStrength");
            Strength->DefaultValue = 0.f;
            auto* Rim = G.Node<UMaterialExpressionFresnel>();
            Rim->Exponent = 3.1f;
            Rim->BaseReflectFraction = Slot == Surface::Glass ? .34f : .19f;
            Emission = G.Add(Emission,G.Multiply(Environment,G.Multiply(Rim,Strength)));
        }
        // Glass and lacquer use the individual finish of each vehicle, including its metal flake.
        G.Output(MP_BaseColor, Base);
        G.Output(MP_Roughness, G.Saturate(Roughness));
        G.Output(MP_Metallic, Metallic);
    }
    G.Output(MP_EmissiveColor, Emission);
    return G.Finish();
}
} // namespace

UAuthorCityCommandlet::UAuthorCityCommandlet() {
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
    ShowErrorCount = true;
}

int32 UAuthorCityCommandlet::Main(const FString&) {
    if (!FApp::CanEverRender()) {
        UE_LOG(LogAuthorCity, Error, TEXT("AuthorCity needs -AllowCommandletRendering and a rendering RHI."));
        return 1;
    }
    const FString Destination = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Generated"));
    if (!IFileManager::Get().MakeDirectory(*Destination, true)) {
        UE_LOG(LogAuthorCity, Error, TEXT("Cannot create %s"), *Destination);
        return 1;
    }

    TMap<FString, UTexture2D*> Textures;
    TArray<UObject*> Assets;
    auto Import = [&](const FString& Name, TextureCompressionSettings Compression, bool Atlas = false) {
        UTexture2D* Texture = ImportTexture(Name, Compression, Atlas);
        if (!Texture) return false;
        Textures.Add(Name, Texture);
        Assets.Add(Texture);
        return true;
    };
    for (const TileRecipe& Tile : Tiles) {
        const FString Stem(Tile.Stem);
        if (!Import(Stem + TEXT("_Color"), TC_Default) ||
            !Import(Stem + TEXT("_Normal"), TC_Normalmap) ||
            !Import(Stem + TEXT("_Roughness"), TC_Grayscale)) return 1;
    }
    if (!Import(TEXT("Letters"), TC_Grayscale, true) ||
        !Import(TEXT("Campaigns"), TC_Default) ||
        !Import(TEXT("Interiors"), TC_Default) ||
        !Import(TEXT("Foliage"), TC_Default)) return 1;
    FAssetCompilingManager::Get().FinishAllCompilation();

    for (const auto& Pair : Textures) {
        if (Pair.Value->GetNumMips() <= 0) {
            UE_LOG(LogAuthorCity, Error, TEXT("No compiled mip levels for %s"), *Pair.Key);
            return 1;
        }
    }
    for (int32 Index = 0; Index < static_cast<int32>(Surface::Count); ++Index) {
        UMaterial* Material = OpenAsset<UMaterial>(FString::Printf(TEXT("M_NS_%d"), Index));
        if (!Material || !BuildMaterial(Material, static_cast<Surface>(Index), Textures)) return 1;
        Assets.Add(Material);
    }

    // Only persist a complete, compiled set. Texture packages precede their consumers.
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Assets) {
        if (!SaveAsset(Asset)) return 1;
    }
    UE_LOG(LogAuthorCity, Display, TEXT("Authored %d textures and %d materials."),
           Textures.Num(), Assets.Num() - Textures.Num());
    return 0;
}

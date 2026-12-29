#include "AuthorCityCommandlet.h"
#include "PostEffects.h"
#include "HarborClouds.h"
#include "HarborWater.h"
#include "RoadWear.h"
#include "TornNoise.h"

#include "../Nightspan/Drive/NSMesh.h"
#include "AssetCompilingManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Engine/Texture2DArray.h"
#include "Engine/TextureCube.h"
#include "Engine/TextureRenderTargetCube.h"
#include "Engine/VolumeTexture.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionBumpOffset.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant2Vector.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionDepthFade.h"
#include "Materials/MaterialExpressionDesaturation.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionDivide.h"
#include "Materials/MaterialExpressionEyeAdaptationInverse.h"
#include "Materials/MaterialExpressionFrac.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMax.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNormalize.h"
#include "Materials/MaterialExpressionPanner.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionPixelNormalWS.h"
#include "Materials/MaterialExpressionSceneDepth.h"
#include "Materials/MaterialExpressionPower.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSceneColor.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionShadowReplace.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionTwoSidedSign.h"
#include "Materials/MaterialExpressionUtils.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialParameterCollection.h"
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

constexpr float AsphaltMeanRoughness = .671f;
constexpr TileRecipe Tiles[] = {
    {Surface::Asphalt,  TEXT("Asphalt"),   .95f, .007f, AsphaltMeanRoughness, .90f, .52f},
    {Surface::Concrete, TEXT("Concrete"), 1.18f, .08f,  .495f,  .65f,  .66f},
    {Surface::FacadeB,  TEXT("FacadeB"),  1.30f, .024f, .131f, 1.08f,  .72f},
    {Surface::Metal,    TEXT("Metal"),     .24f, .79f,  .506f,  .45f,  .12f},
    {Surface::Marking,  TEXT("Marking"),   .34f, .54f,  .506f, 1.25f,  .46f},
    {Surface::Rock,     TEXT("Rock"),    16.00f, .055f, .676f,  .74f,  .92f}
};

// The photographed walls, in the order of night::Cover.
constexpr const TCHAR* Covers[] = {TEXT("OldBrick"), TEXT("Brick"), TEXT("PaintedBrick"), TEXT("Block"), TEXT("Stone"),
                                   TEXT("Tile"), TEXT("Plaster"), TEXT("Cast"), TEXT("Sheet"),
                                   TEXT("Setts"), TEXT("Flags"), TEXT("Slabs"), TEXT("Pavers")};
static_assert(UE_ARRAY_COUNT(Covers) == int32(night::Cover::Count));

constexpr float InkThreshold = .36f;

// The surfaces of a car. Each has a thin copy for a car that fades close to the camera.
constexpr bool OnCars(Surface Slot) {
    return Slot == Surface::Plain || Slot == Surface::Glass || Slot == Surface::Letters ||
           Slot == Surface::Paint || Slot == Surface::Rubber;
}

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

// Keep only the amount of light in each bay. The window openings, frames
// and shade are drawn in the material, independent of source resolution.
// Reproject the same energy onto the exact grid for the subpixel mips.
bool FacadeMask(Surface Slot, const FImage& Color, const FImage& Roughness, FImage& Mask) {
    const bool Housing = Slot == Surface::FacadeA;
    const int32 Size = Housing ? 1024 : 2048;
    const int32 Columns = Housing ? 16 : 40, Rows = Housing ? 12 : 40;
    if (Color.SizeX < Size || Color.SizeX != Color.SizeY ||
        (Housing && (Roughness.SizeX != Color.SizeX || Roughness.SizeY != Color.SizeY))) {
        UE_LOG(LogAuthorCity, Error, TEXT("Invalid facade map for %d bays"), Columns);
        return false;
    }
    const auto Pixels = Color.AsBGRA8();
    const float HalfWidth = Housing ? .25f : .474f;
    const float HalfHeight = Housing ? .407f : .435f;
    const float Sash = Housing ? .012f : .017f;
    const float OpenFraction = 4.f * (HalfWidth - Sash) * HalfHeight;
    TArray<float> Levels;
    Levels.SetNumZeroed(Columns * Rows);
    for (int32 Row = 0; Row < Rows; ++Row) {
        const int32 Y0 = Row * Color.SizeY / Rows, Y1 = (Row+1) * Color.SizeY / Rows;
        for (int32 Col = 0; Col < Columns; ++Col) {
            const int32 X0 = Col * Color.SizeX / Columns, X1 = (Col+1) * Color.SizeX / Columns;
            double Sum = 0;
            for (int32 Y = Y0; Y < Y1; ++Y) {
                for (int32 X = X0; X < X1; ++X) {
                    const int32 Index = Y * Color.SizeX + X;
                    const FLinearColor RGB = FLinearColor::FromSRGBColor(Pixels[Index]);
                    if (Housing) {
                        const float Pane = FMath::Clamp((.42f - Roughness.RawData[Index] / 255.f) * 3.5f,0.f,1.f);
                        Sum += Pane * (RGB * 8.f).GetClamped().GetLuminance();
                    } else {
                        Sum += 2.1f * RGB.GetLuminance();
                    }
                }
            }
            Levels[Row * Columns + Col] = FMath::Clamp(
                float(Sum / ((X1 - X0) * (Y1 - Y0) * OpenFraction)), 0.f, 1.f);
        }
    }
    Mask.Init(Size, Size, ERawImageFormat::G8, EGammaSpace::Linear);
    auto Values = Mask.AsG8();
    for (int32 Y = 0; Y < Size; ++Y) {
        const float V = (Y + .5f) * Rows / Size;
        const bool Pane = FMath::Abs(FMath::Frac(V) - .5f) < HalfHeight;
        for (int32 X = 0; X < Size; ++X) {
            const float U = (X + .5f) * Columns / Size;
            const float Jamb = FMath::Abs(FMath::Frac(U) - .5f);
            const bool Open = Pane && Jamb > Sash && Jamb < HalfWidth;
            const float Light = Levels[int32(V)*Columns + int32(U)];
            Values[Y * Size + X] = Open ? FColor::QuantizeUNormFloatTo8(Light) : 0;
        }
    }
    return true;
}

UTexture2D* TextureFromImage(const FString& Name, const FImage& Image, TextureCompressionSettings Compression,
                             bool Atlas = false, bool Sheet = false);

bool ReadImage(const FString& Source, bool Gray, FImage& Image) {
    const FString File = FPaths::ProjectContentDir() / TEXT("SourceArt") / Source;
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.IsEmpty() ||
        !FImageUtils::DecompressImage(Bytes.GetData(), Bytes.Num(), Image) ||
        Image.NumSlices != 1 || Image.SizeX <= 0 || Image.SizeY <= 0) {
        UE_LOG(LogAuthorCity, Error, TEXT("Invalid or missing source image %s"), *File);
        return false;
    }
    // Copy the encoded bytes. Only the color sampler should decode sRGB.
    Image.GammaSpace = EGammaSpace::Linear;
    Image.ChangeFormat(Gray ? ERawImageFormat::G8 : ERawImageFormat::BGRA8, EGammaSpace::Linear);
    return true;
}

// One layer per wall, all of the same size. Color is divided by three times its own mean, so that a wall keeps the paint it
// gets from every distance, and carries in alpha how much rougher than usual each spot is, around the middle.
UTexture2DArray* WallTexture(const FString& Name, bool Bump) {
    TArray64<uint8> Layers;
    int32 Size = 0;
    for (const TCHAR* Cover : Covers) {
        FImage Image, Roughness;
        const FString Stem = FString(TEXT("Surfaces/")) + Cover;
        if (!ReadImage(Stem + (Bump ? TEXT("_Normal.jpg") : TEXT("_Color.jpg")), false, Image) ||
            (!Bump && !ReadImage(Stem + TEXT("_Roughness.jpg"), true, Roughness))) return nullptr;
        if (!Size) Size = Image.SizeX;
        // Some photographs are only half as high as they are wide and stand in their layer twice.
        const bool Half = Image.SizeY * 2 == Size;
        if (Image.SizeX != Size || (!Half && Image.SizeY != Size) ||
            (!Bump && (Roughness.SizeX != Size || Roughness.SizeY != Image.SizeY))) {
            UE_LOG(LogAuthorCity, Error, TEXT("The photographs of %s have another size"), Cover);
            return nullptr;
        }
        if (!Bump) {
            const auto Pixels = Image.AsBGRA8();
            FLinearColor Sum(0, 0, 0, 0);
            for (int64 Index = 0; Index < Pixels.Num(); ++Index) {
                FLinearColor Texel = FLinearColor::FromSRGBColor(Pixels[Index]);
                Texel.A = Roughness.RawData[Index];
                Sum += Texel;
            }
            const FLinearColor Mean = Sum / Pixels.Num();
            for (int64 Index = 0; Index < Pixels.Num(); ++Index) {
                const FLinearColor Texel = FLinearColor::FromSRGBColor(Pixels[Index]);
                Pixels[Index] = FLinearColor(Texel.R / (3 * Mean.R), Texel.G / (3 * Mean.G), Texel.B / (3 * Mean.B)).ToFColorSRGB();
                Pixels[Index].A = uint8(FMath::Clamp(128 + Roughness.RawData[Index] - Mean.A, 0.f, 255.f));
            }
        }
        for (int32 Copy = Half ? 2 : 1; Copy > 0; --Copy) Layers.Append(Image.RawData);
    }
    auto* Texture = OpenAsset<UTexture2DArray>(TEXT("T_NS_") + Name);
    if (!Texture) return nullptr;
    if (Texture->IsCompiling()) Texture->BlockOnAnyAsyncBuild();
    Texture->PreEditChange(nullptr);
    Texture->Source.Init(Size, Size, UE_ARRAY_COUNT(Covers), 1, TSF_BGRA8, Layers.GetData());
    Texture->CompressionSettings = Bump ? TC_Normalmap : TC_BC7;
    Texture->SRGB = !Bump;
    Texture->bFlipGreenChannel = false; // The source normals are already DirectX.
    Texture->AddressX = Texture->AddressY = TA_Wrap;
    Texture->LODGroup = Bump ? TEXTUREGROUP_WorldNormalMap : TEXTUREGROUP_World;
    Texture->MipGenSettings = TMGS_SimpleAverage;
    Texture->PostEditChange();
    return Texture;
}

UTexture2D* ImportTexture(const FString& Name, TextureCompressionSettings Compression, bool Atlas, FImage* Retain) {
    const bool Sheet = Atlas || Name.StartsWith(TEXT("Foliage"));
    const bool Gray = Compression == TC_Grayscale;
    FImage Image;
    if (!ReadImage((Atlas ? TEXT("Type/") : TEXT("Surfaces/")) + Name + (Sheet ? TEXT(".png") : TEXT(".jpg")), Gray, Image)) return nullptr;
    if (Atlas && (Image.SizeX != 16 * 64 || Image.SizeY != 8 * 96)) {
        UE_LOG(LogAuthorCity, Error, TEXT("Invalid letter atlas %s"), *Name);
        return nullptr;
    }
    UTexture2D* Texture = TextureFromImage(Name, Image, Compression, Atlas, Sheet);
    if (Retain) *Retain = MoveTemp(Image);
    return Texture;
}

UTexture2D* TextureFromImage(const FString& Name, const FImage& Image, TextureCompressionSettings Compression,
                             bool Atlas, bool Sheet) {
    const bool Foliage = Name == TEXT("Foliage");
    const bool Gray = Compression == TC_Grayscale;
    UTexture2D* Texture = OpenAsset<UTexture2D>(TEXT("T_NS_") + Name);
    if (!Texture) return nullptr;
    if (Texture->IsCompiling()) Texture->BlockOnAnyAsyncBuild();
    Texture->PreEditChange(nullptr);
    Texture->Source.Init(Image.SizeX, Image.SizeY, 1, 1, Gray ? TSF_G8 : TSF_BGRA8, Image.RawData.GetData());
    Texture->CompressionSettings = Compression;
    Texture->SRGB = Compression == TC_Default;
    // Retain the full albedo and normal maps. Broad relief and occlusion
    // are deliberately coarser to keep the shared-memory preset small.
    if (Name.EndsWith(TEXT("_Height")) || Name.EndsWith(TEXT("_AO")))
        Texture->MaxTextureSize = 2048;
    Texture->bFlipGreenChannel = false; // The source normals are already DirectX.
    Texture->AddressX = Sheet ? TA_Clamp : TA_Wrap;
    Texture->AddressY = Sheet ? TA_Clamp : TA_Wrap;
    Texture->LODGroup = Compression == TC_Normalmap ? TEXTUREGROUP_WorldNormalMap : TEXTUREGROUP_World;
    Texture->MipGenSettings = TMGS_SimpleAverage;
    if (Name == TEXT("Torn")) Texture->NeverStream = true; // A puff is gone before a finer mip arrives.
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

UTexture2D* CampaignTexture() {
    constexpr int32 Size = 1024;
    FImage Atlas(night::CampaignSheetColumns * Size, night::CampaignSheetRows * Size,
                 ERawImageFormat::BGRA8, EGammaSpace::sRGB);
    for (int32 Index = 0; Index < night::CampaignSheetColumns * night::CampaignSheetRows; ++Index) {
        const FString Source = Index == 0 ? TEXT("Surfaces/Campaigns.png")
                                          : FString::Printf(TEXT("Surfaces/Campaigns%d.png"), Index);
        FImage Sheet;
        if (!ReadImage(Source, false, Sheet)) return nullptr;
        if (Sheet.SizeX != Sheet.SizeY) {
            UE_LOG(LogAuthorCity, Error, TEXT("Expected a square campaign sheet for %s, got %d x %d"),
                   *Source, Sheet.SizeX, Sheet.SizeY);
            return nullptr;
        }
        // ReadImage preserves the encoded bytes. Tell ImageCore to filter them in linear light.
        Sheet.GammaSpace = EGammaSpace::sRGB;
        FImageCore::ResizeImageInPlace(Sheet, Size, Size);
        const int32 X = (Index % night::CampaignSheetColumns) * Size;
        const int32 Y = (Index / night::CampaignSheetColumns) * Size;
        for (int32 Row = 0; Row < Size; ++Row)
            FMemory::Memcpy(Atlas.GetPixelPointer(X, Y + Row), Sheet.GetPixelPointer(0, Row), Sheet.GetStrideBytes());
    }
    return TextureFromImage(TEXT("Campaigns"), Atlas, TC_Default, false, true);
}

UTexture2D* CloudTexture() {
    UTexture2D* Texture = OpenAsset<UTexture2D>(TEXT("T_NS_Clouds"));
    if (!Texture) return nullptr;
    if (Texture->IsCompiling()) Texture->BlockOnAnyAsyncBuild();
    constexpr int32 Size = 1024;
    TArray<FColor> Texels;
    Texels.Reserve(Size * Size);
    for (int Y = 0; Y < Size; ++Y)
        for (int X = 0; X < Size; ++X) Texels.Add(harborCloud(X,Y));

    Texture->PreEditChange(nullptr);
    Texture->Source.Init(Size, Size, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Texels.GetData()));
    Texture->CompressionSettings = TC_Masks;
    Texture->SRGB = false;
    Texture->AddressX = Texture->AddressY = TA_Wrap;
    Texture->NeverStream = true;
    Texture->MipGenSettings = TMGS_SimpleAverage;
    Texture->PostEditChange();
    return Texture;
}

UTexture2D* RoadWearTexture() {
    UTexture2D* Texture = OpenAsset<UTexture2D>(TEXT("T_NS_RoadWear"));
    if (!Texture) return nullptr;
    if (Texture->IsCompiling()) Texture->BlockOnAnyAsyncBuild();
    const std::vector<std::uint8_t> Marks = roadWear();
    TArray<FColor> Texels;
    Texels.Reserve(RoadWearWidth * RoadWearHeight);
    for (std::size_t i = 0; i < Marks.size(); i += 4) Texels.Add(FColor(Marks[i], Marks[i+1], Marks[i+2], Marks[i+3]));

    Texture->PreEditChange(nullptr);
    Texture->Source.Init(RoadWearWidth, RoadWearHeight, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Texels.GetData()));
    Texture->CompressionSettings = TC_BC7;
    Texture->SRGB = false;
    Texture->AddressX = Texture->AddressY = TA_Wrap;
    Texture->MipGenSettings = TMGS_SimpleAverage;
    Texture->PostEditChange();
    return Texture;
}

UTexture2D* WaterTexture(const FString& Name) {
    const bool Flow = Name == TEXT("HarborFlow");
    UTexture2D* Texture = OpenAsset<UTexture2D>(TEXT("T_NS_") + Name);
    if (!Texture) return nullptr;
    if (Texture->IsCompiling()) Texture->BlockOnAnyAsyncBuild();
    constexpr int32 Size = HarborWaterSize;
    TArray<FColor> Texels;
    Texels.Reserve(Size * Size);
    for (int Y = 0; Y < Size; ++Y)
        for (int X = 0; X < Size; ++X) Texels.Add(Flow ? harborFlow(X,Y) : harborWave(X,Y));

    Texture->PreEditChange(nullptr);
    Texture->Source.Init(Size, Size, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Texels.GetData()));
    // Preserve the two independent signed velocities through the mip chain.
    Texture->CompressionSettings = Flow ? TC_VectorDisplacementmap : TC_Normalmap;
    Texture->SRGB = false;
    Texture->bFlipGreenChannel = false;
    Texture->AddressX = Texture->AddressY = Flow ? TA_Clamp : TA_Wrap;
    Texture->LODGroup = Flow ? TEXTUREGROUP_World : TEXTUREGROUP_WorldNormalMap;
    Texture->NeverStream = true;
    Texture->MipGenSettings = TMGS_SimpleAverage;
    Texture->PostEditChange();
    return Texture;
}

// What lacquer and glass mirror. The game films the sky and the street around the driver into these.
struct Mirrors {
    UTextureRenderTargetCube* Sky = nullptr;
    UTextureRenderTargetCube* Street = nullptr;
    UMaterialParameterCollection* Around = nullptr;
};

UTextureRenderTargetCube* MirrorTexture(const TCHAR* Name, int32 Size) {
    auto* Target = OpenAsset<UTextureRenderTargetCube>(Name);
    if (!Target) return nullptr;
    Target->ClearColor = FLinearColor(0, 0, 0, 1); // Alpha says how much of the sky is open.
    Target->bAutoGenerateMips = true;
    Target->Filter = TF_Trilinear;
    Target->Init(Size, PF_FloatRGBA);
    return Target;
}

UMaterialParameterCollection* AroundParameters() {
    auto* Around = OpenAsset<UMaterialParameterCollection>(TEXT("MPC_NS_Around"));
    if (!Around) return nullptr;
    Around->PreEditChange(nullptr);
    // Names keep their ids, by which every material finds them.
    const TPair<const TCHAR*, FLinearColor> Wanted[] = {
        {TEXT("Street"), FLinearColor(0, 0, 0, 0)}, // Where the street was seen from in centimeters, and whether it was.
        {TEXT("Air"), FLinearColor(1, 0, 0, 0)}};   // How open the sky is above the driver, how wet everything is, how far the day has put the lamps out, and what comes back further away.
    for (const auto& [Name, Value] : Wanted) {
        if (Around->GetVectorParameterByName(Name)) continue;
        FCollectionVectorParameter Parameter;
        Parameter.ParameterName = Name;
        Parameter.DefaultValue = Value;
        Around->VectorParameters.Add(Parameter);
    }
    Around->PostEditChange();
    return Around;
}

// Light around the driver, filled while the game runs. Empty it leaves every surface as it is.
constexpr const TCHAR* LightNames[] = {TEXT("Bounce"), TEXT("Lean"), TEXT("Shut")};

UVolumeTexture* LightTexture(const TCHAR* Name) {
    UVolumeTexture* Texture = OpenAsset<UVolumeTexture>(FString(TEXT("T_NS_")) + Name);
    if (!Texture) return nullptr;
    if (Texture->IsCompiling()) Texture->BlockOnAnyAsyncBuild();
    TArray64<uint8> Dark;
    Dark.SetNumZeroed(int64(night::LightAcross) * night::LightAcross * night::LightUp * sizeof(FFloat16Color));
    Texture->PreEditChange(nullptr);
    Texture->Source.Init(night::LightAcross, night::LightAcross, night::LightUp, 1, TSF_RGBA16F, Dark.GetData());
    Texture->CompressionSettings = TC_HDR;
    Texture->SRGB = false;
    Texture->NeverStream = true;
    Texture->MipGenSettings = TMGS_NoMipmaps;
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

    // Color and cover of what glows or shades. Noise eats into smoke, flames and white water, see torn() in NSMesh.h.
    // Everything else on these two surfaces has no tear.
    Expr* Torn(UTexture2D* Noise, Expr* Tint, Expr* Air, bool Shade) {
        auto* Soft = Node<UMaterialExpressionDepthFade>();
        Soft->OpacityDefault = 1.f;
        Soft->FadeDistanceDefault = 30.f;
        auto* Flow = Node<UMaterialExpressionCustom>();
        Flow->Description = TEXT("Noise that runs along what stands still");
        Flow->OutputType = CMOT_Float2;
        Flow->Inputs.Reset();
        ShaderInput(Flow, TEXT("Grain"), UV(0));
        ShaderInput(Flow, TEXT("Finish"), UV(1));
        ShaderInput(Flow, TEXT("Seconds"), Node<UMaterialExpressionTime>());
        Flow->Code = TEXT("return Grain - float2(0.0, frac(Seconds * 0.25) * floor(abs(Finish.y) + 0.001));");
        auto* Puff = Node<UMaterialExpressionCustom>();
        Puff->Description = TEXT("What noise leaves of a puff");
        Puff->OutputType = CMOT_Float4;
        Puff->Inputs.Reset();
        ShaderInput(Puff, TEXT("Tint"), Tint);
        ShaderInput(Puff, TEXT("Finish"), UV(1));
        ShaderInput(Puff, TEXT("Light"), UV(2));
        ShaderInput(Puff, TEXT("Noise"), Channel(Sample(Noise, Flow)));
        ShaderInput(Puff, TEXT("Soft"), Soft);
        ShaderInput(Puff, TEXT("Air"), Air);
        // The pools of the lamps have a full finish and go out by day.
        Puff->Code = FString(TEXT("float Tear = frac(abs(Finish.y) + 0.001) - 0.001;\nif (Tear < 0.001) return float4(Tint * Light.x")) +
                     (Shade ? TEXT(", saturate(Light.x)") : TEXT(" * (Finish.x > 0.9 ? 1.0 - Air.z : 1.0), 1.0")) + TEXT(");\n"
                     "float Left = saturate((Finish.x - Tear * Noise) / (1.0 - Tear));\n"
                     "float3 Color = Tint * pow(max(Tint, 0.0001), 1.0 - Left);\n"
                     "return float4(Color * Light.x * (1.25 - 0.7 * Noise), Light.y * Left * (Finish.y > 0.0 ? Soft : 1.0));");
        return Puff;
    }

    // How a body shades the ground around it. The card only covers the place: what lies behind it tells where the ground is,
    // so that the shade follows a slope and ends at a curb.
    Expr* Grounded(Expr* Puff, Expr* Spot) {
        auto* Near = Node<UMaterialExpressionWorldPosition>();
        Near->WorldPositionShaderOffset = WPT_CameraRelative;
        auto* Shade = Node<UMaterialExpressionCustom>();
        Shade->Description = TEXT("Shade below a body");
        Shade->OutputType = CMOT_Float4;
        Shade->Inputs.Reset();
        ShaderInput(Shade, TEXT("Puff"), Puff);
        ShaderInput(Shade, TEXT("Light"), UV(2));
        ShaderInput(Shade, TEXT("Spot"), Spot);
        ShaderInput(Shade, TEXT("Near"), Near);
        ShaderInput(Shade, TEXT("Behind"), Node<UMaterialExpressionSceneDepth>());
        ShaderInput(Shade, TEXT("Here"), Node<UMaterialExpressionPixelDepth>());
        // The share of the sky that somebody 1.7 m tall and 0.56 m wide hides, coat and arms included.
        Shade->Code = FString::Printf(TEXT("if (Light.x < %f) return Puff;\n"
            "float3 Down = Near * (Behind / Here - 1.0) * 0.01;\n"
            "float2 At = Spot.xy + Down.xy;\n"
            "float Off = length(At);\n"
            "float Hidden = asin(0.28 / max(Off, 0.28)) / 3.1416 * 2.9 / (2.9 + Off * Off) * smoothstep(1.0, 0.5, Off);\n"
            "return float4(0.0, 0.0, 0.0, Hidden * Spot.z * saturate(1.0 - 9.0 * abs(Down.z + 0.03)));"), night::PosedCrowd::Spot-.5f);
        return Shade;
    }

    Expr* Mask(Expr* Source, bool Color) {
        auto* Part = Node<UMaterialExpressionComponentMask>();
        Part->Input.Connect(0, Source);
        Part->R = Part->G = Part->B = Color;
        Part->A = !Color;
        return Part;
    }

    // What the scene tells each part, 0 for everything it says nothing about.
    Expr* Told(const TCHAR* Name, int32 Index) {
        auto* Share = Node<UMaterialExpressionScalarParameter>();
        Share->ParameterName = Name;
        Share->DefaultValue = 0.f;
        Share->bUseCustomPrimitiveData = true;
        Share->PrimitiveDataIndex = Index;
        return Share;
    }

    // How far a car close to the camera has faded, from 0 to 1. All its parts get the same.
    Expr* Gone() {return Told(TEXT("Gone"), 0);}

    // The light of its tail lamps on the bodywork around them.
    Expr* Reddened(Expr* Base) {
        auto* Red = Node<UMaterialExpressionConstant3Vector>();
        Red->Constant = FLinearColor(1.f, .03f, .015f) * (24 * 3.6f * night::TailGlow); // While braking. More than the lenses alone, because the road below throws their light back.
        Expr* Near = Channel(UV(2), true);
        return Multiply(Multiply(Offset(Scale(Base, .96f), .04f), Red), Multiply(Multiply(Near, Near), Told(TEXT("Tail"), 1)));
    }

    // 1 where a car is still there while it fades. The holes move with every picture, so they read as glass.
    // Its shadow stays whole.
    Expr* Solid() {
        auto* Holes = Node<UMaterialExpressionCustom>();
        Holes->Description = TEXT("Holes of a fading car");
        Holes->OutputType = CMOT_Float1;
        Holes->Inputs.SetNum(1);
        Holes->Inputs[0].InputName = TEXT("Gone");
        Holes->Inputs[0].Input.Connect(0, Gone());
        Holes->Code = TEXT("return InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8) < Gone ? 0.0 : 1.0;");
        auto* Whole = Node<UMaterialExpressionConstant>();
        Whole->R = 1.f;
        auto* Pass = Node<UMaterialExpressionShadowReplace>();
        Pass->Default.Connect(0, Holes);
        Pass->Shadow.Connect(0, Whole);
        return Pass;
    }

    // Leaves end softly. Where a pixel holds many of them it lets that share of the pictures through, and their mean is a veil.
    // A sheet that is seen from its edge would be a line, so it fades out.
    Expr* Feathered(Expr* Picture) {
        auto* Edge = Node<UMaterialExpressionCustom>();
        Edge->Description = TEXT("Feathered leaves");
        Edge->OutputType = CMOT_Float1;
        Edge->Inputs.SetNum(1);
        Edge->Inputs[0].InputName = TEXT("Alpha");
        Edge->Inputs[0].Input.Connect(4, Picture); // Its alpha.
        Edge->Code = FString::Printf(TEXT("float3 Place = GetTranslatedWorldPosition(Parameters);\n"
            "float Facing = abs(dot(normalize(cross(ddx(Place), ddy(Place))), Parameters.CameraVector));\n"
            "float Share = frac(InterleavedGradientNoise(Parameters.SvPosition.xy, 0.0) + 0.618034 * float(View.StateFrameIndex & 1023u));\n"
            "return ((Alpha - 0.42) * 1.6 + 0.5) * smoothstep(0.03, 0.18, Facing) - Share + %f;"), InkThreshold);
        auto* Pass = Node<UMaterialExpressionShadowReplace>();
        Pass->Default.Connect(0, Edge);
        Pass->Shadow.Connect(4, Picture);
        return Pass;
    }

    Expr* Even(float Value) {
        auto* Same = Node<UMaterialExpressionConstant>();
        Same->R = Value;
        return Same;
    }

    // A picture brought to the mean of the tint it lies on, so that the vertex color stays in charge.
    Expr* Leveled(Expr* Picture, FLinearColor Gain, float Floor) {
        auto* Scale3 = Node<UMaterialExpressionConstant3Vector>();
        Scale3->Constant = Gain;
        return Offset(Multiply(Picture, Scale3), Floor);
    }

    // 1 where the ground is green or straw, 0 where it is stone, sand or soil.
    Expr* Turf(Expr* Tint, Expr* Height) {
        auto* Share = Node<UMaterialExpressionCustom>();
        Share->Description = TEXT("Turf");
        Share->OutputType = CMOT_Float1;
        Share->Inputs.Reset();
        ShaderInput(Share, TEXT("Tint"), Tint);
        ShaderInput(Share, TEXT("Height"), Height);
        Share->Code = TEXT("float Green = saturate(Tint.g / max(Tint.b, 0.001) * 2.5 - 4.6) * saturate(Tint.g / max(Tint.r, 0.001) * 6.0 - 4.3);\n"
            "return saturate((Green - 0.5) * 3.0 + 0.5 + (0.5 - Height) * 1.4 * (1.0 - abs(Green * 2.0 - 1.0)));");
        return Share;
    }

    // Grass is lush in one place and dry a few steps further. The soft noise of the clouds lies over the land in two sizes.
    Expr* Meadow(UTexture2D* Noise, Expr* Lawn) {
        auto Patches = [&](float Meters) {
            auto* Place = Node<UMaterialExpressionMultiply>();
            Place->A.Connect(1, Node<UMaterialExpressionWorldPosition>()); // XY in centimeters
            Place->ConstB = .01f / Meters;
            return Sample(Noise, Place);
        };
        auto* Mix = Node<UMaterialExpressionCustom>();
        Mix->Description = TEXT("Meadow");
        Mix->OutputType = CMOT_Float3;
        Mix->Inputs.Reset();
        ShaderInput(Mix, TEXT("Lawn"), Lawn);
        ShaderInput(Mix, TEXT("Wide"), Patches(96));
        ShaderInput(Mix, TEXT("Fine"), Patches(17));
        Mix->Code = TEXT("float Dry = saturate((Wide.r + Wide.g - 1.0) * 0.5 + (Fine.r + Fine.g - 1.0) * 0.65 + 0.5 + (Lawn.g - 1.0) * 0.3);\n"
            "return Lawn * lerp(float3(0.66, 0.81, 0.58), float3(1.32, 1.17, 0.97), Dry);");
        return Mix;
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

    UMaterialExpressionTextureSample* Sample(UTexture2D* Texture, Expr* Coord, FName Name = NAME_None) {
        UMaterialExpressionTextureSample* Tex;
        if (Name.IsNone()) Tex = Node<UMaterialExpressionTextureSample>();
        else {
            auto* Parameter = Node<UMaterialExpressionTextureSampleParameter2D>();
            Parameter->ParameterName = Name;
            Tex = Parameter;
        }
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

    Expr* Divide(Expr* A, Expr* B) {
        auto* Quotient = Node<UMaterialExpressionDivide>();
        Quotient->A.Connect(0, A);
        Quotient->B.Connect(0, B);
        return Quotient;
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

    Expr* Blend(Expr* A, Expr* B, Expr* Alpha) {
        auto* Mix = Node<UMaterialExpressionLinearInterpolate>();
        Mix->A.Connect(0, A);
        Mix->B.Connect(0, B);
        Mix->Alpha.Connect(0, Alpha);
        return Mix;
    }

    Expr* HarborSky(Expr* Night, UTexture2D* Clouds) {
        auto* Sky = Node<UMaterialExpressionCustom>();
        Sky->Description = TEXT("Port Sable sky");
        Sky->OutputType = CMOT_Float3;
        const FString File = FPaths::ProjectDir() / TEXT("Source/NightspanEditor/HarborSky.ush");
        if (!FFileHelper::LoadFileToString(Sky->Code, *File)) {
            UE_LOG(LogAuthorCity, Error, TEXT("Missing sky shader %s"), *File);
            Connected = false;
            return Night;
        }
        auto Vector = [&](FName Name, FLinearColor Default) {
            auto* Parameter = Node<UMaterialExpressionVectorParameter>();
            Parameter->ParameterName = Name;
            Parameter->DefaultValue = Default;
            return Parameter;
        };
        auto* Noise = Node<UMaterialExpressionTextureObject>();
        Noise->Texture = Clouds;
        Noise->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Clouds);
        Sky->Inputs.Reset();
        auto Input = [&](FName Name, Expr* Source) {
            auto& Pin = Sky->Inputs.AddDefaulted_GetRef();
            Pin.InputName = Name;
            Pin.Input.Connect(0, Source);
        };
        Input(TEXT("Night"), Night);
        Input(TEXT("ToEye"), Node<UMaterialExpressionCameraVectorWS>());
        Input(TEXT("Sun"), Vector(TEXT("Sun"), FLinearColor(0, -.526783f, -.85f)));
        Input(TEXT("Air"), Vector(TEXT("Air"), FLinearColor(.22f, 0, 0)));
        Input(TEXT("CloudTex"), Noise);
        return Sky;
    }

    // Every picture of the foliage sheet stands on its foot. Whole branches lean a few centimeters, leaves tremble at the tips.
    Expr* Breeze() {
        auto* Sway = Node<UMaterialExpressionCustom>();
        Sway->Description = TEXT("Breeze");
        Sway->OutputType = CMOT_Float3;
        Sway->Inputs.Reset();
        ShaderInput(Sway, TEXT("Sheet"), UV(0));
        ShaderInput(Sway, TEXT("Place"), Node<UMaterialExpressionWorldPosition>());
        ShaderInput(Sway, TEXT("Seconds"), Node<UMaterialExpressionTime>());
        Sway->Code = TEXT("float Free = 1.0 - frac(Sheet.y * 4.0);\n"
            "float Gust = 0.6 + 0.4 * sin(Seconds * 0.41 + dot(Place.xy, float2(0.0011, 0.0007)));\n"
            "float2 Lean = sin(Seconds * float2(1.31, 1.07) + float2(dot(Place.xy, float2(0.0021, 0.0016)), dot(Place.xy, float2(-0.0013, 0.0024))));\n"
            "float Tremble = sin(Seconds * 5.3 + dot(Place, float3(0.031, 0.027, 0.023)));\n"
            "return float3(Lean * 3.6 + Tremble * 0.8, Tremble * 0.7) * Free * Gust;");
        return Sway;
    }

    // Moves every vertex of the crowd to its place. Returns which way the surface faces there, and for the shade below
    // a body where on the ground it is, in meters from the middle, and how dark.
    Expr* Walker(UTexture2D* Any, UVolumeTexture* Lean, bool Shade) {
        auto* Walk = FileShader(TEXT("Walker.ush"));
        ShaderInput(Walk, TEXT("Origin"), Node<UMaterialExpressionWorldPosition>());
        ShaderInput(Walk, TEXT("Size"), GridSize());
        ShaderInput(Walk, TEXT("Lean"), Lean);
        ShaderInput(Walk, TEXT("Sheet"), UV(0));
        ShaderInput(Walk, TEXT("Light"), UV(2));
        for (const TCHAR* Name : {TEXT("People"), TEXT("Poses")}) {
            auto* Object = Node<UMaterialExpressionTextureObjectParameter>();
            Object->ParameterName = Name;
            Object->Texture = Any; // The game brings its own.
            Object->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Any);
            ShaderInput(Walk, Name, Object);
        }
        ShaderOutput(Walk, TEXT("Facing"), CMOT_Float3);
        Output(MP_WorldPositionOffset, Walk);
        auto* Across = Node<UMaterialExpressionVertexInterpolator>();
        Across->Input.Connect(1, Walk);
        if (Shade) return Across;
        auto* Unit = Node<UMaterialExpressionNormalize>();
        Unit->VectorInput.Connect(0, Across);
        return Unit;
    }

    // The same picture at another size, turned by a 3-4-5 triangle.
    Expr* Turned(float Factor, Expr* Coord = nullptr) {
        auto* Turn = Node<UMaterialExpressionCustom>();
        Turn->Description = TEXT("Turned");
        Turn->OutputType = CMOT_Float2;
        Turn->Inputs.Reset();
        ShaderInput(Turn,TEXT("Coord"),Coord ? Coord : UV(0));
        Turn->Code = FString::Printf(TEXT("return %f*float2(dot(Coord,float2(.8,-.6)),dot(Coord,float2(.6,.8)));"),Factor);
        return Turn;
    }

    // 0 up close, 1 beyond the far distance. Both in meters.
    Expr* Afar(float From, float To) {
        const float Span = .01f / (To-From);
        return Saturate(Offset(Scale(Node<UMaterialExpressionPixelDepth>(),Span),-From/(To-From)));
    }

    Expr* Around(UMaterialParameterCollection* From, FName Name) {
        auto* Parameter = Node<UMaterialExpressionCollectionParameter>();
        Parameter->Collection = From;
        Parameter->ParameterName = Name;
        Parameter->ParameterId = From->GetParameterId(Name);
        return Parameter;
    }

    // The sky and the street in lacquer and glass, with the even light of the sky on the color below.
    Expr* Mirror(const Mirrors& Reflected, Expr* Color, Expr* Coat, Expr* Share, Expr* Finish, Expr* Metal, Expr* Open) {
        auto* Shader = Node<UMaterialExpressionCustom>();
        Shader->Description = TEXT("Mirror");
        Shader->OutputType = CMOT_Float3;
        const FString File = FPaths::ProjectDir() / TEXT("Source/NightspanEditor/Mirror.ush");
        if (!FFileHelper::LoadFileToString(Shader->Code, *File)) {
            UE_LOG(LogAuthorCity, Error, TEXT("Missing mirror shader %s"), *File);
            Connected = false;
        }
        Shader->Inputs.Reset();
        ShaderInput(Shader, TEXT("Facing"), Node<UMaterialExpressionPixelNormalWS>());
        ShaderInput(Shader, TEXT("ToEye"), Node<UMaterialExpressionCameraVectorWS>());
        ShaderInput(Shader, TEXT("Color"), Color);
        ShaderInput(Shader, TEXT("Coat"), Coat);
        ShaderInput(Shader, TEXT("Share"), Share);
        ShaderInput(Shader, TEXT("Finish"), Finish);
        ShaderInput(Shader, TEXT("Metal"), Metal);
        ShaderInput(Shader, TEXT("Open"), Open);
        for (const auto& [Name, Texture] : {std::pair{TEXT("SkyMirror"), Reflected.Sky}, std::pair{TEXT("StreetMirror"), Reflected.Street}}) {
            ShaderInput(Shader, Name, Texture);
        }
        for (const TCHAR* Name : {TEXT("Street"), TEXT("Air")}) ShaderInput(Shader, Name, Around(Reflected.Around, Name));
        return Shader;
    }

    Expr* GridSize() {
        auto* Size = Node<UMaterialExpressionConstant3Vector>();
        Size->Constant = FLinearColor(1.f/(100*night::LightAcross*night::LightStep), 1.f/(100*night::LightAcross*night::LightStep),
                                      1.f/(100*night::LightUp*night::LightStep));
        return Size;
    }

    // Color of the light that the surroundings throw back, and in alpha how much of the sky is in view. See NSSurroundings.h.
    Expr* Surroundings(TConstArrayView<UVolumeTexture*> Light, Expr* Air, Expr* Facing) {
        Expr* Size = GridSize();
        auto* Repeat = Node<UMaterialExpressionFrac>();
        Repeat->Input.Connect(0, Multiply(Node<UMaterialExpressionWorldPosition>(), Size));
        auto* Near = Node<UMaterialExpressionWorldPosition>();
        Near->WorldPositionShaderOffset = WPT_CameraRelative;
        auto* Field = Node<UMaterialExpressionCustom>();
        Field->Description = TEXT("Light of the surroundings");
        Field->OutputType = CMOT_Float4;
        Field->Inputs.Reset();
        ShaderInput(Field, TEXT("Place"), Repeat);
        ShaderInput(Field, TEXT("Size"), Size);
        ShaderInput(Field, TEXT("Near"), Near);
        ShaderInput(Field, TEXT("Air"), Air);
        ShaderInput(Field, TEXT("Facing"), Facing ? Facing : Node<UMaterialExpressionVertexNormalWS>());
        for (int32 Index = 0; Index < Light.Num(); ++Index) ShaderInput(Field, LightNames[Index], Light[Index]);
        Field->Code = FString::Printf(
            // Off the surface, and higher over the ground, where awnings and parked things crowd a point.
            TEXT("float3 At = Place + Facing * Size * (%f * (0.5 + 0.4 * saturate(Facing.z)));\n")
            TEXT("float3 M = Near * .01;\n")
            TEXT("float Reach = saturate((%f - max(abs(M.x), abs(M.y))) / 40.0) * saturate((%f - M.z) / 16.0) * saturate((M.z + %f) / 6.0);\n")
            TEXT("float4 B = Texture3DSampleLevel(Bounce, BounceSampler, At, 0);\n")
            TEXT("float4 L = Texture3DSampleLevel(Lean, LeanSampler, At, 0);\n")
            TEXT("float4 S = Texture3DSampleLevel(Shut, ShutSampler, At, 0);\n")
            TEXT("float Upward = 0.5 + 0.5 * Facing.z;\n")
            TEXT("float Blocked = saturate((B.a + 2.0 * dot(S.xyz, Facing) + 0.625 * (3.0 * Facing.z * Facing.z - 1.0) * S.w) / max(Upward, 0.12));\n")
            // Further out a mean has to do. The ground in the picture of the sky gives way to the real one.
            TEXT("float3 Back = lerp(Air.www, B.rgb * max(0.0, 1.0 + 2.0 * dot(L.xyz, Facing)), Reach);\n")
            TEXT("return float4(Back, (1.0 - lerp(0.4, Blocked, Reach)) * Upward / lerp(0.14, 1.0, Upward));"),
            100*night::LightStep, night::LightAcross*night::LightStep*.5f-44, night::LightUp*night::LightStep*.5f-4,
            night::LightUp*night::LightStep*.25f-2);
        return Field;
    }

    Expr* TangentEye() {
        auto* View = Node<UMaterialExpressionTransform>();
        View->Input.Connect(0, Node<UMaterialExpressionCameraVectorWS>());
        View->TransformSourceType = TRANSFORMSOURCE_World;
        View->TransformType = TRANSFORM_Tangent;
        return View;
    }

    FString ShaderFile(const TCHAR* Source) {
        FString Code;
        const FString File = FPaths::ProjectDir() / TEXT("Source/NightspanEditor") / Source;
        if (!FFileHelper::LoadFileToString(Code, *File)) {
            UE_LOG(LogAuthorCity, Error, TEXT("Missing shader %s"), *File);
            Connected = false;
        }
        return Code;
    }

    UMaterialExpressionCustom* FileShader(const TCHAR* Source) {
        auto* Shader = Node<UMaterialExpressionCustom>();
        Shader->Description = Source;
        Shader->OutputType = CMOT_Float3;
        Shader->Code = ShaderFile(Source);
        Shader->Inputs.Reset();
        return Shader;
    }

    UMaterialExpressionCustom* WindowShader(const TCHAR* Source) {
        auto* Shader = FileShader(Source);
        ShaderInput(Shader,TEXT("WindowUV"),UV(0));
        ShaderInput(Shader,TEXT("ToEye"),TangentEye());
        return Shader;
    }

    void ShaderInput(UMaterialExpressionCustom* Shader, FName Name, Expr* Value) {
        auto& Pin = Shader->Inputs.AddDefaulted_GetRef();
        Pin.InputName = Name;
        Pin.Input.Connect(0,Value);
    }

    void ShaderInput(UMaterialExpressionCustom* Shader, FName Name, UTexture* Map) {
        auto* Object = Node<UMaterialExpressionTextureObject>();
        Object->Texture = Map;
        Object->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Map);
        ShaderInput(Shader, Name, Object);
    }

    void ShaderOutput(UMaterialExpressionCustom* Shader, FName Name, ECustomMaterialOutputType Type) {
        auto& Pin = Shader->AdditionalOutputs.AddDefaulted_GetRef();
        Pin.OutputName = Name;
        Pin.OutputType = Type;
        Shader->RebuildOutputs();
    }

    Expr* Component(Expr* Source, int32 Pin, int32 Index) {
        auto* Mask = Node<UMaterialExpressionComponentMask>();
        Mask->Input.Connect(Pin, Source);
        Mask->R = Index == 0;
        Mask->G = Index == 1;
        Mask->B = Index == 2;
        Mask->A = false;
        return Mask;
    }

    // Hands a shader the photographs of every Cover, and in front of its code their mean colors and sizes.
    void Photographs(UMaterialExpressionCustom* Shader) {
        FString Code = FString::Printf(TEXT("const float4 Walls[%d] = {"), int32(UE_ARRAY_COUNT(Covers)));
        for (const night::CoverLook& Look : night::CoverLooks) {
            const FLinearColor Mean = FLinearColor::FromSRGBColor(FColor((Look.color >> 16) & 255, (Look.color >> 8) & 255, Look.color & 255));
            Code += FString::Printf(TEXT("float4(%f, %f, %f, %f), "), Mean.R, Mean.G, Mean.B, Look.size);
        }
        Shader->Code = Code + TEXT("};\n") + Shader->Code;
        for (const TCHAR* Name : {TEXT("WallColor"), TEXT("WallBump")})
            ShaderInput(Shader, Name, FindObjectChecked<UTexture2DArray>(nullptr, *FString::Printf(TEXT("/Game/Generated/T_NS_%s.T_NS_%s"), Name, Name)));
    }

    void Bump(Expr* Source, int32 Pin) {
        auto* Mask = Node<UMaterialExpressionComponentMask>();
        Mask->Input.Connect(Pin, Source);
        Mask->R = Mask->G = Mask->B = true;
        Mask->A = false;
        Output(MP_Normal, Mask);
    }

    // Puts the photographed walls in front of a shader. Housing asks for the piers between apartment windows.
    void WallInputs(UMaterialExpressionCustom* Shader, bool Housing) {
        Shader->Code = FString::Printf(TEXT("#undef HOUSING\n#define HOUSING %d\n"), Housing ? 1 : 0) +
                       TEXT("#undef SampleWall\n#define SampleWall(Map, At) Map.SampleBias(Map##Sampler, At, View.MaterialTextureMipBias)\n") +
                       ShaderFile(TEXT("Wall.ush")) + Shader->Code;
        ShaderInput(Shader, TEXT("Shelter"), Channel(UV(2), true));
        Photographs(Shader);
    }

    Expr* Wall(Expr* Tint, Expr*& Roughness, Expr*& Cavity) {
        auto* Shader = Node<UMaterialExpressionCustom>();
        Shader->Description = TEXT("Photographed wall");
        Shader->OutputType = CMOT_Float3;
        Shader->Inputs.Reset();
        Shader->Code.Reset();
        WallInputs(Shader, false);
        auto* Rain = Node<UMaterialExpressionScalarParameter>();
        Rain->ParameterName = TEXT("RoadWetness");
        Rain->DefaultValue = 1;
        ShaderInput(Shader, TEXT("Coord"), UV(0));
        ShaderInput(Shader, TEXT("Tint"), Tint);
        ShaderInput(Shader, TEXT("Rough"), Roughness);
        ShaderInput(Shader, TEXT("Rain"), Rain);
        ShaderOutput(Shader, TEXT("Finish"), CMOT_Float2);
        ShaderOutput(Shader, TEXT("Bump"), CMOT_Float3);
        Bump(Shader, 2);
        Roughness = Component(Shader, 1, 0);
        Cavity = Component(Shader, 1, 1);
        return Shader;
    }

    // Offices take their grain from a photograph, apartments stand between photographed walls, which alone take the tint.
    Expr* Facade(Expr* Tint, UTexture2D* Schedule, Expr* Grain, Expr* Relief, Expr* FineNormal, UTexture* Sky, Expr* Around,
                 Expr*& Emission, Expr*& Roughness, Expr*& Metallic, Expr*& Cavity, Expr*& Glazed) {
        const bool Housing = !Grain;
        auto* Shader = WindowShader(TEXT("Facade.ush"));
        if (Housing) {
            WallInputs(Shader,true);
            ShaderInput(Shader,TEXT("Tint"),Tint);
        }
        else {
            Shader->Code = TEXT("#undef HOUSING\n#define HOUSING 0\n") + Shader->Code;
            ShaderInput(Shader,TEXT("Grain"),Grain);
            ShaderInput(Shader,TEXT("FineNormal"),FineNormal);
            ShaderInput(Shader,TEXT("Relief"),Relief);
            ShaderInput(Shader,TEXT("Porosity"),Relief);
        }
        // Recover an exact room value from the unobstructed left pane,
        // without relying on derivatives of the quantized coordinates.
        auto* Centers = Node<UMaterialExpressionCustom>();
        Centers->Description = TEXT("Left pane");
        Centers->OutputType = CMOT_Float2;
        Centers->Inputs.Reset();
        ShaderInput(Centers,TEXT("Coord"),UV(0));
        Centers->Code = Housing ?
            TEXT("return (floor(Coord*float2(16,12))+float2(.37,.5))/float2(16,12);") :
            TEXT("return (floor(Coord*40)+float2(.27,.5))/40;");
        auto* Light = Sample(Schedule,Centers);
        Light->MipValueMode = TMVM_MipLevel;
        Light->AutomaticViewMipBias = false;
        Light->ConstMipValue = 0;
        ShaderInput(Shader,TEXT("RoomPower"),Channel(Light));
        ShaderInput(Shader,TEXT("IntegratedPower"),Channel(Sample(Schedule,UV(0))));
        for (const TCHAR* Name : {TEXT("WindowLight"),TEXT("WindowFinish"),TEXT("WindowNormal"),TEXT("WindowGlass")})
            ShaderOutput(Shader,Name,CMOT_Float3);
        auto Components = [&](int32 Index, bool R, bool G, bool B) {
            auto* Mask = Node<UMaterialExpressionComponentMask>();
            Mask->Input.Connect(Index,Shader);
            Mask->R = R;
            Mask->G = G;
            Mask->B = B;
            Mask->A = false;
            return Mask;
        };
        Emission = Multiply(Emission,Components(1,true,true,true));
        Roughness = Add(Scale(Roughness,.26f),Scale(Components(2,true,false,false),.74f));
        Metallic = Add(Scale(Metallic,.45f),Scale(Components(2,false,true,false),.55f));
        Cavity = Components(2,false,false,true);
        Glazed = Components(4,false,false,true);
        Output(MP_Normal,Components(3,true,true,true));

        // Coated office glass throws back more than the windows of a flat.
        Expr* Base = Housing ? static_cast<Expr*>(Shader) : Multiply(Tint,Shader);
        auto* Panes = WindowShader(TEXT("Panes.ush"));
        Panes->OutputType = CMOT_Float4;
        Panes->Code = (Housing ? TEXT("const float Still = .11; const float2 Bays = float2(16,12);\n") :
                                 TEXT("const float Still = .22; const float2 Bays = 40;\n")) + Panes->Code;
        ShaderInput(Panes,TEXT("Glass"),Components(4,true,true,true));
        ShaderInput(Panes,TEXT("Color"),Base);
        ShaderInput(Panes,TEXT("Around"),Around);
        ShaderInput(Panes,TEXT("SkyMirror"),Sky);
        Expr* Behind = Offset(Scale(Mask(Panes,false),-1.f),1.f);
        Emission = Add(Multiply(Emission,Behind),Mask(Panes,true));
        return Multiply(Base,Behind);
    }

    Expr* Wetness() {
        auto* Rain = Node<UMaterialExpressionScalarParameter>();
        Rain->ParameterName = TEXT("RoadWetness");
        Rain->DefaultValue = 1;
        return Multiply(Rain, Offset(Scale(Channel(UV(2), true), -1.f), 1.f));
    }

    // The slabs of sidewalks and forecourts count something else in their corners, so their photo lies over the world.
    Expr* Grounded(Expr* Metallic) {
        auto* Coord = Node<UMaterialExpressionCustom>();
        Coord->Description = TEXT("Photo of the concrete");
        Coord->OutputType = CMOT_Float2;
        Coord->Inputs.Reset();
        ShaderInput(Coord, TEXT("Metal"), Metallic);
        ShaderInput(Coord, TEXT("Place"), Meters());
        ShaderInput(Coord, TEXT("Corner"), UV(0));
        Coord->Code = TEXT("return Metal < -1.5 ? Place / 2.4 : Corner;");
        return Coord;
    }

    Expr* Meters() {
        auto* Place = Node<UMaterialExpressionMultiply>();
        Place->A.Connect(1, Node<UMaterialExpressionWorldPosition>()); // XY in centimeters
        Place->ConstB = .01f;
        return Place;
    }

    // The wear map laid over the world, for paint and slabs that do not know their place on the road.
    Expr* Marks(const TMap<FString, UTexture2D*>& Textures) {
        auto* Span = Node<UMaterialExpressionConstant2Vector>();
        Span->R = 1.f / 12800;
        Span->G = 1.f / 1280;
        auto* Spot = Node<UMaterialExpressionMultiply>();
        Spot->A.Connect(1, Node<UMaterialExpressionWorldPosition>()); // XY in centimeters
        Spot->B.Connect(0, Span);
        return Sample(Textures.FindChecked(TEXT("RoadWear")), Spot);
    }

    // Color, finish and relief of asphalt. Lane tells where on the road a point is, see laneMark() in NSRoadMesh.cpp.
    Expr* Road(const TMap<FString, UTexture2D*>& Textures, Expr* Tint, Expr* Wet, Expr*& Roughness, Expr*& Cavity) {
        auto* Shader = FileShader(TEXT("Road.ush"));
        Shader->Code = TEXT("#define SampleTile(Map, At) Texture2DSampleBias(Map, Map##Sampler, At, View.MaterialTextureMipBias)\n"
                            "#define SampleGrad(Map, At, X, Y) Texture2DSampleGrad(Map, Map##Sampler, At, X, Y)\n") + Shader->Code;
        ShaderInput(Shader, TEXT("Coord"), UV(0));
        ShaderInput(Shader, TEXT("Place"), Meters());
        ShaderInput(Shader, TEXT("Tint"), Tint);
        ShaderInput(Shader, TEXT("Finish"), Roughness);
        auto* Lane = Node<UMaterialExpressionCustom>();
        Lane->Description = TEXT("Place on the road");
        Lane->OutputType = CMOT_Float2;
        Lane->Inputs.Reset();
        ShaderInput(Lane, TEXT("Finish"), UV(1));
        ShaderInput(Lane, TEXT("Light"), UV(2));
        Lane->Code = TEXT("return float2(Light.x, Finish.y);");
        ShaderInput(Shader, TEXT("Lane"), Lane);
        ShaderInput(Shader, TEXT("Wet"), Wet);
        const std::pair<const TCHAR*, const TCHAR*> Maps[] = {
            {TEXT("ColorMap"), TEXT("Asphalt_Color")}, {TEXT("RoughMap"), TEXT("Asphalt_Roughness")},
            {TEXT("NormalMap"), TEXT("Asphalt_Normal")}, {TEXT("OcclusionMap"), TEXT("Asphalt_AO")}, {TEXT("WearMap"), TEXT("RoadWear")}};
        for (const auto& [Pin, Name] : Maps) ShaderInput(Shader, Pin, Textures.FindChecked(Name));
        ShaderOutput(Shader, TEXT("Surface"), CMOT_Float2);
        ShaderOutput(Shader, TEXT("Bump"), CMOT_Float3);
        Roughness = Component(Shader, 1, 0);
        Cavity = Component(Shader, 1, 1);
        auto* Bump = Node<UMaterialExpressionComponentMask>();
        Bump->Input.Connect(2, Shader);
        Bump->R = Bump->G = Bump->B = true;
        Bump->A = false;
        Output(MP_Normal, Bump);
        return Shader;
    }

    // 1 on ground, 0 on walls and soffits.
    Expr* Level() {
        auto* Up = Node<UMaterialExpressionComponentMask>();
        Up->R = Up->G = Up->A = false;
        Up->B = true;
        Up->Input.Connect(0, Node<UMaterialExpressionVertexNormalWS>());
        return Saturate(Offset(Scale(Up, 5.f), -4.f));
    }

    // Color, finish and normal of concrete. Metal tells what kind of ground it is, see NSMesh.h.
    Expr* Slab(const TMap<FString, UTexture2D*>& Textures, Expr* Tint, Expr* Base, Expr* Grain, Expr* Fine, Expr* Wet, Expr* Metallic,
               Expr*& Roughness) {
        auto* Shader = FileShader(TEXT("Slab.ush"));
        Shader->Code = ShaderFile(TEXT("Paving.ush")) + ShaderFile(TEXT("Roof.ush")) + Shader->Code;
        Photographs(Shader);
        ShaderInput(Shader, TEXT("Tint"), Tint);
        ShaderInput(Shader, TEXT("Grain"), Grain);
        ShaderInput(Shader, TEXT("Fine"), Fine);
        ShaderInput(Shader, TEXT("Base"), Base);
        ShaderInput(Shader, TEXT("Rough"), Roughness);
        ShaderInput(Shader, TEXT("Wet"), Wet);
        ShaderInput(Shader, TEXT("Level"), Level());
        ShaderInput(Shader, TEXT("Metal"), Metallic);
        ShaderInput(Shader, TEXT("Place"), Meters());
        ShaderInput(Shader, TEXT("Count"), UV(0));
        ShaderInput(Shader, TEXT("Marks"), Marks(Textures));
        ShaderOutput(Shader, TEXT("Finish"), CMOT_Float1);
        ShaderOutput(Shader, TEXT("Bump"), CMOT_Float3);
        Bump(Shader, 2);
        Roughness = Component(Shader, 1, 0);
        return Shader;
    }

    void Waves(UTexture2D* Detail, UTexture2D* Flow, Expr*& Roughness, Expr*& Metallic) {
        // Both rectangular and clipped basin faces carry world XY / 12 m.
        auto* Origin = Node<UMaterialExpressionConstant2Vector>();
        Origin->R = HarborFlowOrigin.x;
        Origin->G = HarborFlowOrigin.y;
        Expr* Chart = Add(Scale(UV(0), 12.f / HarborFlowSpan), Origin);
        Expr* Field = Sample(Flow, Chart);
        auto* Current = Node<UMaterialExpressionComponentMask>();
        Current->Input.Connect(0, Field);
        Current->R = Current->G = true;
        Current->B = Current->A = false;
        Expr* Velocity = Offset(Current, -.5f);
        auto* Chop = Node<UMaterialExpressionComponentMask>();
        Chop->Input.Connect(0, Field);
        Chop->R = Chop->G = Chop->A = false;
        Chop->B = true;

        auto Drift = [&](float Period, float X, float Y) {
            auto* Pan = Node<UMaterialExpressionPanner>();
            Pan->Coordinate.Connect(0, Scale(UV(0), 12.f / Period));
            Pan->SpeedX = X / Period;
            Pan->SpeedY = Y / Period;
            Pan->bFractionalPart = true;
            return Pan;
        };
        // Refract wind crests through the narrows. The shorter ripples
        // travel more slowly and are carried by the local surface current.
        constexpr float WindTile = 38.4f, RippleTile = 3.17f, Seconds = 3.f;
        Expr* Wind = Sample(Detail, Add(Drift(WindTile, 1.93f, .36f), Scale(Velocity, -6.f / WindTile)));
        Expr* RippleUV = Drift(RippleTile, .48f, -.16f);
        auto* Clock = Node<UMaterialExpressionTime>();
        Clock->bOverride_Period = true;
        Clock->Period = Seconds;
        auto* Cycle = Node<UMaterialExpressionAdd>();
        Cycle->A.Connect(0, Scale(Clock, 1.f / Seconds));
        Cycle->B.Connect(4, Field); // Phase offset from alpha.
        auto Phase = [&](float Delay) {
            auto* Wrap = Node<UMaterialExpressionFrac>();
            Wrap->Input.Connect(0, Offset(Cycle, Delay));
            return Offset(Wrap, -.5f);
        };
        Expr* Displacement = Scale(Velocity, -Seconds / RippleTile);
        auto Advect = [&](Expr* Age) {
            return Sample(Detail, Add(RippleUV, Multiply(Displacement, Age)));
        };
        // Each sample resets at zero weight, bounding distortion over long drives.
        Expr* First = Phase(0.f);
        auto* Fade = Node<UMaterialExpressionAbs>();
        Fade->Input.Connect(0, Scale(First, 2.f));
        Expr* Ripples = Blend(Advect(First), Advect(Phase(.5f)), Fade);
        // Long crests run across the others, so that no patch of sea looks like the next one.
        Expr* Swell = Sample(Detail, Drift(127.f, 2.9f, -1.3f));
        Expr* WavesNormal = Add(Add(Scale(Wind, .52f), Scale(Ripples, .30f)), Scale(Swell, .34f));
        // Hydrant pools share this slot with smoother UV1 finishes.
        Expr* Strength = Multiply(Roughness, Offset(Scale(Chop, 2.6f), 2.4f));
        Output(MP_Normal, Normal(WavesNormal, 1.f, Strength));
        Roughness = Add(Roughness, Scale(Offset(Chop, -.4f), .092f));

        // Water is dielectric. Default Lit supplies Fresnel and the weather-lit
        // sky and screen reflections, including the rise at grazing angles.
        auto* Zero = Node<UMaterialExpressionConstant>();
        Zero->R = 0;
        Metallic = Zero;
        auto* Specular = Node<UMaterialExpressionConstant>();
        Specular->R = .26f; // F0 = .08 * .26, for an index of refraction near 1.34.
        Output(MP_Specular, Specular);
    }

    // The sheet of the bay. Lifts it, and returns its color. The scene hands over the waves, the chart and the wake.
    Expr* Sea(const TMap<FString, UTexture2D*>& Textures, Expr* Tint, Expr* Day, Expr*& Emission, Expr*& Roughness, Expr*& Metallic) {
        const auto Told = [&](UMaterialExpressionCustom* Shader) {
            Shader->Code = ShaderFile(TEXT("SeaWaves.ush")) + Shader->Code;
            ShaderInput(Shader, TEXT("Place"), Meters());
            const auto Vector = [&](const FString& Name) {
                auto* Parameter = Node<UMaterialExpressionVectorParameter>();
                Parameter->ParameterName = FName(*Name);
                Parameter->DefaultValue = FLinearColor(0, 0, Name == TEXT("Patch") ? 1 : 0, 0);
                auto& Pin = Shader->Inputs.AddDefaulted_GetRef();
                Pin.InputName = FName(*Name);
                Pin.Input.Connect(5, Parameter); // All four.
            };
            for (int32 Index = 0; Index < 8; ++Index) Vector(FString::Printf(TEXT("Wave%d"), Index));
            Vector(TEXT("Patch"));
            for (const TCHAR* Name : {TEXT("Chart"), TEXT("Wake")}) {
                auto* Object = Node<UMaterialExpressionTextureObjectParameter>();
                Object->ParameterName = Name;
                Object->Texture = Textures.FindChecked(TEXT("HarborFlow")); // The game brings its own.
                Object->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Object->Texture);
                ShaderInput(Shader, Name, Object);
            }
        };
        auto* Lift = FileShader(TEXT("SeaRise.ush"));
        Told(Lift);
        auto* Near = Node<UMaterialExpressionWorldPosition>();
        Near->WorldPositionShaderOffset = WPT_CameraRelative;
        ShaderInput(Lift, TEXT("Near"), Near);
        Output(MP_WorldPositionOffset, Lift);

        auto* Shader = FileShader(TEXT("Sea.ush"));
        Told(Shader);
        ShaderInput(Shader, TEXT("Tint"), Tint);
        auto* Gale = Node<UMaterialExpressionScalarParameter>();
        Gale->ParameterName = TEXT("Gale");
        ShaderInput(Shader, TEXT("Gale"), Gale);
        ShaderInput(Shader, TEXT("Day"), Day);
        // Sizes without a common measure and four headings, so that no patch looks like the next one. The crests in the
        // picture stand across its U. Sea.ush turns the slopes back by the same headings.
        UTexture2D* Detail = Textures.FindChecked(TEXT("HarborWaves"));
        const auto Drift = [&](float Period, float Speed, float Heading) {
            auto* At = Node<UMaterialExpressionCustom>();
            At->Description = TEXT("Along and across a heading");
            At->OutputType = CMOT_Float2;
            At->Inputs.Reset();
            ShaderInput(At, TEXT("Place"), Meters());
            At->Code = FString::Printf(TEXT("float2 Way; sincos(radians(%f), Way.y, Way.x); return float2(dot(Place, Way), dot(Place, float2(-Way.y, Way.x))) / %f;"), Heading, Period);
            auto* Pan = Node<UMaterialExpressionPanner>();
            Pan->Coordinate.Connect(0, At);
            Pan->SpeedX = -Speed / Period;
            Pan->SpeedY = 0;
            Pan->bFractionalPart = true;
            return Pan;
        };
        // They run slowly, because a picture made of several earlier ones smears what moves in it.
        ShaderInput(Shader, TEXT("Wind"), Sample(Detail, Drift(38.4f, .45f, -78.f)));
        ShaderInput(Shader, TEXT("Small"), Sample(Detail, Drift(7.3f, .22f, -128.f)));
        ShaderInput(Shader, TEXT("Cross"), Sample(Detail, Drift(16.1f, .30f, -36.f)));
        ShaderInput(Shader, TEXT("Long"), Sample(Detail, Drift(127.f, .8f, -101.f)));
        UTexture2D* Noise = Textures.FindChecked(TEXT("Torn"));
        auto* Lather = Node<UMaterialExpressionTextureObject>();
        Lather->Texture = Noise;
        Lather->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Noise);
        ShaderInput(Shader, TEXT("Lather"), Lather);
        ShaderInput(Shader, TEXT("Fine"), Channel(Sample(Noise, Drift(2.9f, .10f, 60.f))));
        ShaderInput(Shader, TEXT("Grain"), Channel(Sample(Noise, Drift(.83f, .05f, 200.f))));
        ShaderInput(Shader, TEXT("Coarse"), Channel(Sample(Noise, Drift(13.7f, .17f, -113.f))));
        ShaderOutput(Shader, TEXT("Bump"), CMOT_Float3);
        ShaderOutput(Shader, TEXT("Finish"), CMOT_Float1);
        ShaderOutput(Shader, TEXT("Ashore"), CMOT_Float1);
        ShaderOutput(Shader, TEXT("Glow"), CMOT_Float3);
        auto* Bump = Node<UMaterialExpressionComponentMask>();
        Bump->Input.Connect(1, Shader);
        Bump->R = Bump->G = Bump->B = true;
        Bump->A = false;
        Output(MP_Normal, Bump);
        auto* Glow = Node<UMaterialExpressionComponentMask>();
        Glow->Input.Connect(4, Shader);
        Glow->R = Glow->G = Glow->B = true;
        Glow->A = false;
        Emission = Add(Emission, Glow);
        Roughness = Component(Shader, 2, 0);
        Output(MP_OpacityMask, Component(Shader, 3, 0));
        Metallic = Even(0);
        Output(MP_Specular, Even(.26f)); // F0 = .08 * .26, for an index of refraction near 1.34.
        return Shader;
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

bool BuildLowBeam(UMaterial* Material) {
    Material->PreEditChange(nullptr);
    Editor::DeleteAllMaterialExpressions(Material);
    Material->MaterialDomain = MD_LightFunction;
    Material->BlendMode = BLEND_Opaque;
    Material->SetShadingModel(MSM_Unlit);
    // The mask uses only unscaled UV0. The cone of the light takes it to zero at the edges.
    Material->bForceCompatibleWithLightFunctionAtlas = true;
    MaterialGraph G(Material);
    auto* Beam = G.Node<UMaterialExpressionCustom>();
    Beam->Description = TEXT("Low beam");
    Beam->OutputType = CMOT_Float1;
    Beam->Inputs.SetNum(1);
    Beam->Inputs[0].InputName = TEXT("BeamUV");
    Beam->Inputs[0].Input.Connect(0, G.UV(0));
    // UE projects U up and V right. At 1.2 m above level road the downward slope is 1.2 / distance.
    // Half-power widths in slope space let the broad foreground fade into a longer, narrower beam.
    // The spot already applies grazing incidence and linear falloff in squared distance out to 85 m.
    Beam->Code =
        TEXT("float2 ray = (BeamUV * 2.0 - 1.0) * tan(radians(42.0));\n")
        TEXT("float2 slope = float2(ray.y, -ray.x);\n")
        TEXT("float2 core = (slope - float2(0.0, 0.05)) / float2(0.145, 0.125);\n")
        TEXT("float2 fan = (slope - float2(0.0, 0.065)) / float2(0.31, 0.22);\n")
        TEXT("float2 shoulder = (slope - float2(0.18, 0.045)) / float2(0.22, 0.19);\n")
        TEXT("float beam = 0.52 * exp2(-dot(core, core)) + 0.37 * exp2(-dot(fan, fan))\n")
        TEXT("           + 0.14 * exp2(-dot(shoulder, shoulder));\n")
        // Feather the cutoff over several atlas texels, lifting it slightly on the right.
        TEXT("float lift = 0.006 * smoothstep(-0.15, 0.25, slope.x);\n")
        TEXT("float dipped = smoothstep(0.018, 0.054, slope.y + lift);\n")
        TEXT("float2 spill = slope / float2(0.42, 0.16);\n")
        TEXT("return beam * dipped + 0.02 * exp2(-dot(spill, spill));");
    G.Output(MP_EmissiveColor, Beam);
    return G.Finish();
}

// The ghost of the best run. Every layer of the car paints the same color over the scene as it was without
// the car, so it stays one flat shape however many parts overlap. It looks the same in any light.
bool BuildGhost(UMaterial* Material) {
    Material->PreEditChange(nullptr);
    Editor::DeleteAllMaterialExpressions(Material);
    Material->TwoSided = true;
    Material->BlendMode = BLEND_Translucent;
    Material->SetShadingModel(MSM_Unlit);
    Material->bUseTranslucencyVertexFog = false;
    MaterialGraph G(Material);
    auto* Color = G.Node<UMaterialExpressionVectorParameter>();
    Color->ParameterName = TEXT("GhostColor");
    Color->DefaultValue = FLinearColor::White;
    auto* Strength = G.Node<UMaterialExpressionScalarParameter>();
    Strength->ParameterName = TEXT("GhostStrength");
    Strength->DefaultValue = 0.f;
    auto* Whole = G.Node<UMaterialExpressionConstant>();
    Whole->R = 1.f;
    G.Output(MP_Opacity, Whole);
    Expr* Seen = G.Multiply(Color, G.Node<UMaterialExpressionEyeAdaptationInverse>());
    G.Output(MP_EmissiveColor, G.Blend(G.Node<UMaterialExpressionSceneColor>(), Seen, Strength));
    return G.Finish();
}

bool BuildMaterial(UMaterial* Material, Surface Slot, const TMap<FString, UTexture2D*>& Textures, TConstArrayView<UVolumeTexture*> Light,
                   const Mirrors& Reflected, bool Walks = false, bool Sheet = false) {
    const bool Letters = Slot == Surface::Letters;
    const bool Foliage = Slot == Surface::Foliage;
    const bool Spill = Slot == Surface::Spill;
    const bool Sky = Slot == Surface::Sky;
    const bool Display = Slot == Surface::Display;
    const bool Shade = Slot == Surface::Shade;
    const bool Pane = Slot == Surface::Pane;
    const bool Unlit = Spill || Sky || Display || Shade;

    Material->PreEditChange(nullptr);
    Editor::DeleteAllMaterialExpressions(Material);
    Material->TwoSided = !Pane; // The far windows of a car would darken what is behind them once more.
    Material->BlendMode = Letters || Foliage || Sheet ? BLEND_Masked : Spill ? BLEND_Additive :
                          Shade ? BLEND_Translucent : Pane ? BLEND_AlphaComposite : BLEND_Opaque;
    if (Pane) {
        // Every window mirrors the sky and the lamps at its own place, and moves with its car in the next picture.
        Material->TranslucencyLightingMode = TLM_SurfacePerPixelLighting;
        Material->bOutputTranslucentVelocity = true;
    }
    Material->bIsSky = Sky;
    Material->SetShadingModel(Unlit ? MSM_Unlit : Foliage ? MSM_TwoSidedFoliage :
                              Slot == Surface::Paint ? MSM_ClearCoat : MSM_DefaultLit);
    Material->OpacityMaskClipValue = InkThreshold;

    MaterialGraph G(Material);
    Expr* Facing = Walks ? G.Walker(Textures.FindChecked(TEXT("Torn")), Light[1], Shade) : nullptr;
    Material->bTangentSpaceNormal = !Walks && !Sheet;
    auto* Tint = G.Node<UMaterialExpressionPower>();
    Tint->Base.Connect(0, G.Node<UMaterialExpressionVertexColor>());
    Tint->ConstExponent = 2.2f;
    Expr* Intensity = G.Channel(G.UV(2));
    if (Letters) {
        auto* Mask = G.Sample(Textures.FindChecked(TEXT("Letters")), G.UV(0));
        Mask->MipValueMode = TMVM_MipBias;
        Mask->ConstMipValue = -1;
        G.Output(MP_OpacityMask, G.Multiply(G.Channel(Mask), G.Solid()));
        // Painted labels and license plates have no lamp of their own.
        Intensity = G.AtLeast(G.Scale(Intensity, 2.4f), 1.1f);
    } else if (Slot == Surface::Plain) {
        Intensity = G.Scale(Intensity, 3.6f);
    } else if (Slot == Surface::FacadeA || Slot == Surface::FacadeB || Display) {
        Intensity = G.Scale(Intensity, 2.2f);
    }
    if (OnCars(Slot) && !Letters) G.Output(MP_OpacityMask, G.Solid()); // Only its thin copy uses it.
    Expr* LampColor = Tint;
    if (Slot == Surface::FacadeB) {
        // Office glazing tints reflected daylight more than room light.
        auto* Amount = G.Node<UMaterialExpressionConstant>();
        Amount->R = .65f;
        auto* Lamp = G.Node<UMaterialExpressionDesaturation>();
        Lamp->Input.Connect(0,Tint);
        Lamp->Fraction.Connect(0,Amount);
        Lamp->LuminanceFactors = FLinearColor(.2126f,.7152f,.0722f,0.f);
        LampColor = Lamp;
    }
    Expr* Emission = G.Multiply(LampColor, Intensity);
    if (Sky) Emission = G.HarborSky(Emission, Textures.FindChecked(TEXT("Clouds")));
    if (Display)
        Emission = G.Multiply(Emission, G.Sample(Textures.FindChecked(TEXT("Campaigns")), G.UV(0), TEXT("DisplayImage")));
    if (Shade || Spill) {
        Expr* Puff = G.Torn(Textures.FindChecked(TEXT("Torn")), Tint, G.Around(Reflected.Around, TEXT("Air")), Shade);
        if (Walks) Puff = G.Grounded(Puff, Facing);
        Emission = G.Mask(Puff, true);
        G.Output(MP_Opacity, G.Mask(Puff, false));
    }
    if (!Unlit) {
        Expr* Finish = G.UV(1);
        Expr* Roughness = G.Channel(Finish);
        Expr* Metallic = G.Channel(Finish, true);
        Expr* Base = Tint;
        Expr* Cavity = nullptr;
        Expr* Glazed = nullptr; // How much of a wall is glass, which brings its own light of the sky.
        Expr* Around = G.Surroundings(Light, G.Around(Reflected.Around, TEXT("Air")), Facing);
        if (Foliage) {
            auto* Bough = G.Sample(Textures.FindChecked(TEXT("Foliage")), G.UV(0));
            G.Output(MP_OpacityMask, G.Feathered(Bough));
            Base = G.Multiply(Bough, Tint);
            // Light that comes through a leaf is yellower than what it throws back.
            auto* Through = G.Node<UMaterialExpressionConstant3Vector>();
            Through->Constant = FLinearColor(.95f, 1.05f, .42f);
            G.Output(MP_SubsurfaceColor, G.Multiply(Base, Through));
            auto* Shine = G.Node<UMaterialExpressionConstant>();
            Shine->R = .15f; // Needles and leaves glitter one by one, a whole branch does not.
            G.Output(MP_Specular, Shine);
            // The normals already face out of the crown on both sides of a sheet. Undo the turn for the back.
            G.Output(MP_Normal, G.Multiply(G.Normal(G.Sample(Textures.FindChecked(TEXT("Foliage_Normal")), G.UV(0)), .8f),
                                           G.Node<UMaterialExpressionTwoSidedSign>()));
            G.Output(MP_WorldPositionOffset, G.Breeze());
            Emission = G.Multiply(Base, Intensity);
        }
        if (Slot == Surface::Interior) {
            Expr* Room = G.WindowShader(TEXT("Rooms.ush"));
            Emission = G.Multiply(Emission, G.Scale(Room, 2.8f));
            Base = G.Multiply(G.Scale(Room, .30f), Tint);
        }

        if (Slot == Surface::Wall) {
            Base = G.Wall(Tint, Roughness, Cavity);
            Emission = G.Multiply(Base, Intensity);
        } else if (Slot == Surface::FacadeA) {
            Base = G.Facade(Tint, Textures.FindChecked(TEXT("FacadeA_Windows")), nullptr, nullptr, nullptr, Reflected.Sky, Around,
                            Emission, Roughness, Metallic, Cavity, Glazed);
        }
        for (const TileRecipe& Tile : Tiles) {
            if (Slot != Tile.Slot) continue;
            if (Slot == Surface::Asphalt) {
                // Glow and metal tell the place on the road here.
                Base = G.Road(Textures, Tint, G.Wetness(), Roughness, Cavity);
                Emission = Metallic = G.Node<UMaterialExpressionConstant>();
                break;
            }
            const FString Stem(Tile.Stem);
            Expr* Coord = Slot==Surface::Concrete ? G.Grounded(Metallic) : G.UV(0);
            const bool Facade = Slot==Surface::FacadeB;
            Expr* Height = nullptr;
            if (UTexture2D* Texture = Textures.FindRef(Stem + TEXT("_Height"))) {
                Height = G.Channel(G.Sample(Texture,Coord));
                if (!Facade) {
                    auto* Offset = G.Node<UMaterialExpressionBumpOffset>();
                    Offset->Coordinate.Connect(0,Coord);
                    Offset->Height.Connect(0,Height);
                    Offset->HeightRatio = Slot==Surface::Rock ? .009f : .0025f;
                    Offset->ReferencePlane = .50f;
                    Coord = Offset;
                }
            }
            // From afar a hillside of 3 m tiles turns into a net. Blend them into a 26 m
            // cut that still meets itself at every 128 m cell boundary. For rock that cut shows a whole mountainside.
            const bool Ground = Slot==Surface::Rock || Slot==Surface::Concrete;
            Expr* Broad = Ground ? G.Turned(Slot==Surface::Rock ? 1.f/10 : 5.f/32, Coord) : nullptr;
            Expr* Distance = Ground ? G.Afar(20,90) : nullptr;
            auto Read = [&](UTexture2D* Texture) -> Expr* {
                Expr* Near = G.Sample(Texture,Coord);
                return Ground ? G.Blend(Near,G.Sample(Texture,Broad),Distance) : Near;
            };
            if (Slot == Surface::Rock) {
                // Green ground is grass. It grows from the hollows of the stone outwards.
                auto Picture = [&](const TCHAR* Name) {return Textures.FindChecked(Name);};
                Expr* Turf = G.Turf(Tint, Height);
                Expr* Apart = G.Saturate(G.Add(Turf, Distance)); // Nothing of the stone nearby is left here.
                Expr* Cliff = G.Sample(Picture(TEXT("Crags_Color")),Broad);
                Expr* Stone = G.Blend(G.Offset(G.Scale(G.Sample(Picture(TEXT("Rock_Color")),Coord), Tile.ColorGain), Tile.ColorFloor),
                                      G.Blend(G.Offset(G.Scale(G.Channel(Cliff,true),5.5f),.18f), G.Leveled(Cliff,{3.9f,5.5f,12.5f},.18f), G.Even(.35f)), Distance);
                Expr* Lawn = G.Meadow(Picture(TEXT("Clouds")), G.Blend(G.Leveled(G.Sample(Picture(TEXT("Grass_Color")),G.UV(0)), {6.2f,4.9f,20.f}, 0),
                                                                          G.Leveled(G.Sample(Picture(TEXT("Grass_Color")),Broad), {4.3f,3.4f,14.f}, .26f), Distance));
                Expr* AO = G.Blend(G.Offset(G.Scale(Height,.5f),.64f), G.Even(1), Apart); // Its hollows are its shade.
                Cavity = G.Offset(G.Scale(AO,.82f),.18f);
                Base = G.Saturate(G.Multiply(Tint, G.Multiply(G.Blend(Stone,Lawn,Turf), G.Offset(G.Scale(AO,.45f),.55f))));
                Roughness = G.Add(Roughness, G.Scale(Apart,.04f));
                Expr* Relief = G.Blend(G.Blend(G.Sample(Picture(TEXT("Rock_Normal")),Coord), G.Sample(Picture(TEXT("Crags_Normal")),Broad), Distance),
                                       G.Sample(Picture(TEXT("Grass_Normal")),G.UV(0)), Turf);
                G.Output(MP_Normal, G.Normal(Relief, Tile.NormalStrength));
                break;
            }
            const auto Far = Distance;
            if (Slot == Surface::Concrete) {
                // The photo has scratches that would stand in a row. Up close the broad cut covers every other cloud.
                Expr* Cloud = G.Component(G.Marks(Textures), 0, 2);
                Distance = G.Saturate(G.Add(Distance, G.Multiply(G.Level(), G.Saturate(G.Offset(G.Scale(Cloud, 5.f), -2.4f)))));
            }
            Expr* AO = nullptr;
            if (UTexture2D* Texture = Textures.FindRef(Stem + TEXT("_AO"))) AO = G.Channel(Read(Texture));
            Expr* Color = Read(Textures.FindChecked(Stem + TEXT("_Color")));
            Distance = Far;
            Expr* Normal = Read(Textures.FindChecked(Stem + TEXT("_Normal")));
            UTexture2D* RoughTile = Textures.FindChecked(Stem + TEXT("_Roughness"));
            Expr* Grain = G.Channel(Read(RoughTile));
            if (Facade) {
                check(Height);
                UTexture2D* Schedule = Textures.FindChecked(Stem + TEXT("_Windows"));
                Base = G.Facade(Tint, Schedule, Grain, Height, Normal, Reflected.Sky, Around, Emission, Roughness, Metallic, Cavity, Glazed);
                break;
            }
            Base = G.Saturate(G.Multiply(Tint, G.Offset(G.Scale(Color, Tile.ColorGain), Tile.ColorFloor)));
            if (AO) {
                Cavity = G.Offset(G.Scale(AO,.82f),.18f);
                Base = G.Multiply(Base, G.Offset(G.Scale(AO,.22f),.78f));
            }
            Roughness = G.Add(Roughness, G.Scale(G.Offset(Grain, -Tile.MeanRoughness), Tile.RoughnessGain));

            Expr* Wet = Slot == Surface::Marking || Slot == Surface::Concrete ? G.Wetness() : nullptr;
            if (Slot == Surface::Concrete) {
                Base = G.Slab(Textures, Tint, Base, Grain, Normal, Wet, Metallic, Roughness);
                Metallic = G.Saturate(Metallic);
                break;
            }
            if (Slot == Surface::Marking) {
                // Match the road's 4 m projection. Exposed aggregate and cracks
                // interrupt the pigment and its return, fading out in coarse mips.
                auto* RoadUV = G.Node<UMaterialExpressionMultiply>();
                RoadUV->A.Connect(1, G.Node<UMaterialExpressionWorldPosition>()); // XY in centimeters
                RoadUV->ConstB = 1.f / 400;
                Expr* Grit = G.Channel(G.Sample(Textures.FindChecked(TEXT("Asphalt_Roughness")), RoadUV));
                Expr* Wear = G.Add(G.Offset(Grit, -AsphaltMeanRoughness), G.Scale(G.Offset(Grain, -Tile.MeanRoughness), .5f));
                // Tires grind some lengths down to the stones and leave others whole.
                auto* Coverage = G.Node<UMaterialExpressionCustom>();
                Coverage->Description = TEXT("What is left of the paint");
                Coverage->OutputType = CMOT_Float1;
                Coverage->Inputs.Reset();
                G.ShaderInput(Coverage, TEXT("Wear"), Wear);
                G.ShaderInput(Coverage, TEXT("Marks"), G.Marks(Textures));
                Coverage->Code = TEXT("float Whole = max(Marks.b, 0.36); return (1.0 - 0.75 * saturate(7.0 * Wear + 2.2 * (0.42 - Whole))) * (0.68 + 0.6 * Whole) * (1.0 - 0.6 * Marks.g);");
                Roughness = G.Blend(G.Offset(G.Scale(Roughness,.55f), .36f), Roughness, Wet);
                Base = G.Multiply(Base, Coverage);
                Emission = G.Multiply(Emission, Coverage);
            }
            G.Output(MP_Normal, G.Normal(Normal, Tile.NormalStrength));
            break;
        }
        if (Sheet) {
            Base = G.Sea(Textures, Tint, G.Around(Reflected.Around, TEXT("Air")), Emission, Roughness, Metallic);
            // Nothing out there hides the sky. A fast eye would only see what the grid still holds of some other place.
            auto* Clear = G.Node<UMaterialExpressionCustom>();
            Clear->Description = TEXT("Open water");
            Clear->OutputType = CMOT_Float4;
            Clear->Inputs.Reset();
            G.ShaderInput(Clear, TEXT("Around"), Around);
            G.ShaderInput(Clear, TEXT("Ashore"), G.Component(Base, 3, 0));
            Clear->Code = TEXT("return lerp(Around, float4(0.0, 0.0, 0.0, 1.0), saturate((Ashore - 34.0) / 40.0));");
            Around = Clear;
        }
        else if (Slot == Surface::Water) {
            G.Waves(Textures.FindChecked(TEXT("HarborWaves")), Textures.FindChecked(TEXT("HarborFlow")),
                    Roughness, Metallic);
        }
        const bool Paint = Slot == Surface::Paint;
        if (Paint) {
            // Broaden reflections from the base paint independently of the
            // polished clear coat. Buildings and traffic use the default.
            auto* BaseOffset = G.Node<UMaterialExpressionScalarParameter>();
            BaseOffset->ParameterName = TEXT("BaseRoughnessOffset");
            BaseOffset->DefaultValue = 0.f;
            Roughness = G.Add(Roughness, BaseOffset);
        }
        if (Facing) G.Output(MP_Normal, Facing);
        Expr* View = G.Mask(Around, false);
        const bool Mirrored = Paint || Pane || Slot == Surface::Glass;
        Expr* Share = G.Offset(G.Scale(Metallic, Paint ? .1f : 0.f), Paint ? .62f : 1.f); // Of the coat, for lamps and mirror image alike.
        if (Mirrored) {
            Expr* Coat = Paint ? G.Scale(G.Channel(Finish), .55f) : Roughness;
            Emission = G.Add(Emission, G.Mirror(Reflected, Base, Coat, Share, Roughness, Metallic, View));
            // The engine would add its own even hemisphere to that.
            auto* None = G.Node<UMaterialExpressionConstant>();
            None->R = 0.f;
            View = None;
        }
        if (Paint) {
            // Panels are painted on the outside. Their back is the dark lining of cabins and wheel arches.
            Expr* Outside = G.Saturate(G.Node<UMaterialExpressionTwoSidedSign>());
            Base = G.Multiply(Base, G.Offset(G.Scale(Outside, .96f), .04f));
            Emission = G.Multiply(Emission, Outside);
            G.Output(MP_CustomData0, G.Multiply(Outside, Share));
            G.Output(MP_CustomData1, G.Scale(G.Channel(Finish), .55f));
            Roughness = G.Offset(G.Multiply(Outside, G.Offset(Roughness, -.9f)), .9f);
            Metallic = G.Multiply(Metallic, Outside);
        }
        if (Pane) {
            // The mirror image lies on top of what one sees inside, and takes over where the glass turns away.
            auto* Rim = G.Node<UMaterialExpressionFresnel>();
            Rim->Exponent = 5.f;
            Rim->BaseReflectFraction = .04f;
            Expr* Here = G.Offset(G.Scale(G.Gone(), -1.f), 1.f);
            G.Output(MP_Opacity, G.Multiply(Here, G.Saturate(G.Add(G.Channel(G.UV(2), true), Rim))));
            G.Output(MP_Specular, G.Scale(Here, .5f));
            Base = G.Multiply(Base, Here);
            Emission = G.Multiply(Emission, Here);
        }
        Expr* Returned = G.Multiply(G.Multiply(Base, G.Offset(G.Scale(Metallic,-1.f),1.f)), G.Mask(Around, true));
        if (Cavity) {
            View = G.Multiply(Cavity, View);
            Returned = G.Multiply(Cavity, Returned);
        }
        if (Glazed) View = G.Multiply(View, G.Offset(G.Scale(Glazed, -1.f), 1.f));
        G.Output(MP_AmbientOcclusion, View);
        Emission = G.Add(Emission, Returned);
        if (!Walks && (Paint || Slot == Surface::Plain || Slot == Surface::Rubber)) Emission = G.Add(Emission, G.Reddened(Base));
        if (!Pane) Emission = G.Divide(Emission, G.Offset(G.Scale(G.Saturate(View), night::HiddenShare), 1.f - night::HiddenShare));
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
    auto RegisterTexture = [&](const FString& Name, UTexture2D* Texture) {
        if (!Texture) return false;
        Textures.Add(Name, Texture);
        Assets.Add(Texture);
        return true;
    };
    auto Import = [&](const FString& Name, TextureCompressionSettings Compression, bool Atlas = false,
                      FImage* Retain = nullptr) {
        return RegisterTexture(Name, ImportTexture(Name, Compression, Atlas, Retain));
    };
    for (const TileRecipe& Tile : Tiles) {
        const FString Stem(Tile.Stem);
        const bool Facade = Tile.Slot == Surface::FacadeB;
        FImage Color;
        if (!Import(Stem + TEXT("_Color"), TC_Default, false, Facade ? &Color : nullptr) ||
            !Import(Stem + TEXT("_Normal"), TC_Normalmap) ||
            (Tile.Slot!=Surface::Rock && !Import(Stem + TEXT("_Roughness"), TC_Grayscale))) return 1;
        if ((Facade || Tile.Slot==Surface::Rock || Tile.Slot==Surface::Concrete) &&
            !Import(Stem + TEXT("_Height"),TC_Grayscale)) return 1;
        if (Tile.Slot==Surface::Asphalt &&
            !Import(Stem + TEXT("_AO"),TC_Grayscale)) return 1;
        if (Facade) {
            FImage Mask;
            const FString Name = Stem + TEXT("_Windows");
            if (!FacadeMask(Tile.Slot, Color, {}, Mask) ||
                !RegisterTexture(Name, TextureFromImage(Name, Mask, TC_Grayscale))) return 1;
        }
    }
    {
        // Of the photographed apartments only the light behind the windows is left.
        FImage Color, Roughness, Mask;
        const FString Name = TEXT("FacadeA_Windows");
        if (!ReadImage(TEXT("Surfaces/FacadeA_Color.jpg"), false, Color) ||
            !ReadImage(TEXT("Surfaces/FacadeA_Roughness.jpg"), true, Roughness) ||
            !FacadeMask(Surface::FacadeA, Color, Roughness, Mask) ||
            !RegisterTexture(Name, TextureFromImage(Name, Mask, TC_Grayscale))) return 1;
    }
    for (const bool Bump : {false, true}) {
        UTexture2DArray* Walls = WallTexture(Bump ? TEXT("WallBump") : TEXT("WallColor"), Bump);
        if (!Walls) return 1;
        Assets.Add(Walls);
    }
    if (!Import(TEXT("Letters"), TC_Grayscale, true) ||
        !RegisterTexture(TEXT("Campaigns"), CampaignTexture()) ||
        !Import(TEXT("Grass_Color"), TC_Default) || !Import(TEXT("Grass_Normal"), TC_Normalmap) ||
        !Import(TEXT("Crags_Color"), TC_Default) || !Import(TEXT("Crags_Normal"), TC_Normalmap) ||
        !Import(TEXT("Foliage"), TC_Default) || !Import(TEXT("Foliage_Normal"), TC_Normalmap)) return 1;
    if (!RegisterTexture(TEXT("Clouds"), CloudTexture()) || !RegisterTexture(TEXT("RoadWear"), RoadWearTexture())) return 1;
    const std::vector<std::uint8_t> Noise = tornNoise();
    FImage Torn(TornNoiseSize, TornNoiseSize, ERawImageFormat::G8, EGammaSpace::Linear);
    FMemory::Memcpy(Torn.RawData.GetData(), Noise.data(), Noise.size());
    if (!RegisterTexture(TEXT("Torn"), TextureFromImage(TEXT("Torn"), Torn, TC_Grayscale))) return 1;
    for (const TCHAR* Name : {TEXT("HarborWaves"), TEXT("HarborFlow")}) {
        UTexture2D* Texture = WaterTexture(Name);
        if (!Texture) return 1;
        Textures.Add(Name, Texture);
        Assets.Add(Texture);
    }
    FAssetCompilingManager::Get().FinishAllCompilation();

    for (const auto& Pair : Textures) {
        if (Pair.Value->GetNumMips() <= 0) {
            UE_LOG(LogAuthorCity, Error, TEXT("No compiled mip levels for %s"), *Pair.Key);
            return 1;
        }
    }
    const Mirrors Reflected{MirrorTexture(TEXT("T_NS_SkyMirror"), 256), MirrorTexture(TEXT("T_NS_StreetMirror"), 128), AroundParameters()};
    if (!Reflected.Sky || !Reflected.Street || !Reflected.Around) return 1;
    Assets.Append({Reflected.Sky, Reflected.Street, Reflected.Around});
    TArray<UVolumeTexture*> Light;
    for (const TCHAR* Name : LightNames) {
        UVolumeTexture* Texture = LightTexture(Name);
        if (!Texture) return 1;
        Light.Add(Texture);
        Assets.Add(Texture);
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (int32 Index = 0; Index < static_cast<int32>(Surface::Count); ++Index) {
        UMaterial* Material = OpenAsset<UMaterial>(FString::Printf(TEXT("M_NS_%d"), Index));
        if (!Material || !BuildMaterial(Material, static_cast<Surface>(Index), Textures, Light, Reflected)) return 1;
        Assets.Add(Material);
        if (static_cast<Surface>(Index) == Surface::Plain || static_cast<Surface>(Index) == Surface::Shade) {
            UMaterial* Walker = OpenAsset<UMaterial>(FString::Printf(TEXT("M_NS_Walk_%d"), Index));
            if (!Walker || !BuildMaterial(Walker, static_cast<Surface>(Index), Textures, Light, Reflected, true)) return 1;
            Assets.Add(Walker);
        }
        if (static_cast<Surface>(Index) == Surface::Water) {
            UMaterial* Sheet = OpenAsset<UMaterial>(TEXT("M_NS_Sea"));
            if (!Sheet || !BuildMaterial(Sheet, Surface::Water, Textures, Light, Reflected, false, true)) return 1;
            Assets.Add(Sheet);
        }
        if (!OnCars(static_cast<Surface>(Index))) continue;
        auto* Thin = OpenAsset<UMaterialInstanceConstant>(FString::Printf(TEXT("M_NS_Thin_%d"), Index));
        if (!Thin) return 1;
        Thin->PreEditChange(nullptr);
        Thin->SetParentEditorOnly(Material);
        Thin->BasePropertyOverrides.bOverride_BlendMode = true;
        Thin->BasePropertyOverrides.BlendMode = BLEND_Masked;
        Thin->PostEditChange();
        Assets.Add(Thin);
    }

    UMaterial* Beam = OpenAsset<UMaterial>(TEXT("M_NS_LowBeam"));
    if (!Beam || !BuildLowBeam(Beam)) return 1;
    Assets.Add(Beam);
    UMaterial* Frost = OpenAsset<UMaterial>(TEXT("M_NS_Frost"));
    if (!Frost || !BuildFrost(Frost)) return 1;
    Assets.Add(Frost);
    UMaterial* Motion = OpenAsset<UMaterial>(TEXT("M_NS_RoadMotion"));
    if (!Motion || !BuildRoadMotion(Motion)) return 1;
    Assets.Add(Motion);
    UMaterial* Ghost = OpenAsset<UMaterial>(TEXT("M_NS_Ghost"));
    if (!Ghost || !BuildGhost(Ghost)) return 1;
    Assets.Add(Ghost);

    // Only persist a complete, compiled set. Texture packages precede their consumers.
    FAssetCompilingManager::Get().FinishAllCompilation();
    for (UObject* Asset : Assets) {
        if (!SaveAsset(Asset)) return 1;
    }
    UE_LOG(LogAuthorCity, Display, TEXT("Authored %d textures and %d materials."),
           Textures.Num(), Assets.Num() - Textures.Num());
    return 0;
}

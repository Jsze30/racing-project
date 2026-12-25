#include "AuthorCityCommandlet.h"
#include "Frost.h"
#include "HarborClouds.h"
#include "HarborWater.h"
#include "TornNoise.h"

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
#include "Materials/MaterialExpressionAbs.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionBumpOffset.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant2Vector.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionDepthFade.h"
#include "Materials/MaterialExpressionDesaturation.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionEyeAdaptationInverse.h"
#include "Materials/MaterialExpressionFrac.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMax.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNormalize.h"
#include "Materials/MaterialExpressionPanner.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionPower.h"
#include "Materials/MaterialExpressionReflectionVectorWS.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSceneColor.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionShadowReplace.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTextureSampleParameterCube.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionUtils.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceConstant.h"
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
    {Surface::FacadeA,  TEXT("FacadeA"),  1.15f, .012f, .343f,  .91f,  .86f},
    {Surface::FacadeB,  TEXT("FacadeB"),  1.30f, .024f, .131f, 1.08f,  .72f},
    {Surface::Metal,    TEXT("Metal"),    3.15f, .20f,  .266f, 1.30f,  .66f},
    {Surface::Marking,  TEXT("Marking"),   .34f, .54f,  .506f, 1.25f,  .46f},
    {Surface::Rock,     TEXT("Rock"),    16.00f, .055f, .676f,  .74f,  .92f}
};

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

UTexture2D* ImportTexture(const FString& Name, TextureCompressionSettings Compression, bool Atlas, FImage* Retain) {
    const bool Foliage = Name == TEXT("Foliage");
    const bool Sheet = Atlas || Foliage || Name == TEXT("Campaigns");
    const bool Gray = Compression == TC_Grayscale;
    auto ReadImage = [&](const FString& Stem, FImage& Image) {
        const FString File = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("SourceArt"),
            Atlas ? TEXT("Type") : TEXT("Surfaces"), Stem + (Sheet ? TEXT(".png") : TEXT(".jpg")));
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.IsEmpty() ||
            !FImageUtils::DecompressImage(Bytes.GetData(), Bytes.Num(), Image) ||
            Image.NumSlices != 1 || Image.SizeX <= 0 || Image.SizeY <= 0 ||
            (Atlas && (Image.SizeX != 16 * 64 || Image.SizeY != 8 * 96))) {
            UE_LOG(LogAuthorCity, Error, TEXT("Invalid or missing source image %s"), *File);
            return false;
        }
        // Copy the encoded bytes. Only the color sampler should decode sRGB.
        Image.GammaSpace = EGammaSpace::Linear;
        Image.ChangeFormat(Gray ? ERawImageFormat::G8 : ERawImageFormat::BGRA8, EGammaSpace::Linear);
        return true;
    };
    FImage Image;
    if (!ReadImage(Name, Image)) return nullptr;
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
    Expr* Torn(UTexture2D* Noise, Expr* Tint, bool Shade) {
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
        Puff->Code = FString(TEXT("float Tear = frac(abs(Finish.y) + 0.001) - 0.001;\nif (Tear < 0.001) return float4(Tint * Light.x, ")) +
                     (Shade ? TEXT("saturate(Light.x)") : TEXT("1.0")) + TEXT(");\n"
                     "float Left = saturate((Finish.x - Tear * Noise) / (1.0 - Tear));\n"
                     "float3 Color = Tint * pow(max(Tint, 0.0001), 1.0 - Left);\n"
                     "return float4(Color * Light.x * (1.25 - 0.7 * Noise), Light.y * Left * (Finish.y > 0.0 ? Soft : 1.0));");
        return Puff;
    }

    Expr* Mask(Expr* Source, bool Color) {
        auto* Part = Node<UMaterialExpressionComponentMask>();
        Part->Input.Connect(0, Source);
        Part->R = Part->G = Part->B = Color;
        Part->A = !Color;
        return Part;
    }

    // 1 where a car is still there while it fades. The holes move with every picture, so they read as glass.
    // All parts of a car get the same share from the scene. Its shadow stays whole.
    Expr* Solid() {
        auto* Gone = Node<UMaterialExpressionScalarParameter>();
        Gone->ParameterName = TEXT("Gone");
        Gone->DefaultValue = 0.f;
        Gone->bUseCustomPrimitiveData = true;
        Gone->PrimitiveDataIndex = 0;
        auto* Holes = Node<UMaterialExpressionCustom>();
        Holes->Description = TEXT("Holes of a fading car");
        Holes->OutputType = CMOT_Float1;
        Holes->Inputs.SetNum(1);
        Holes->Inputs[0].InputName = TEXT("Gone");
        Holes->Inputs[0].Input.Connect(0, Gone);
        Holes->Code = TEXT("return InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8) < Gone ? 0.0 : 1.0;");
        auto* Whole = Node<UMaterialExpressionConstant>();
        Whole->R = 1.f;
        auto* Pass = Node<UMaterialExpressionShadowReplace>();
        Pass->Default.Connect(0, Holes);
        Pass->Shadow.Connect(0, Whole);
        return Pass;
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

    // The same picture at another size, turned by a 3-4-5 triangle.
    Expr* Turned(float Factor) {
        auto* Turn = Node<UMaterialExpressionCustom>();
        Turn->Description = TEXT("Turned");
        Turn->OutputType = CMOT_Float2;
        Turn->Inputs.Reset();
        ShaderInput(Turn,TEXT("Coord"),UV(0));
        Turn->Code = FString::Printf(TEXT("return %f*float2(dot(Coord,float2(.8,-.6)),dot(Coord,float2(.6,.8)));"),Factor);
        return Turn;
    }

    // 0 up close, 1 beyond the far distance. Both in meters.
    Expr* Afar(float From, float To) {
        const float Span = .01f / (To-From);
        return Saturate(Offset(Scale(Node<UMaterialExpressionPixelDepth>(),Span),-From/(To-From)));
    }

    Expr* TangentEye() {
        auto* View = Node<UMaterialExpressionTransform>();
        View->Input.Connect(0, Node<UMaterialExpressionCameraVectorWS>());
        View->TransformSourceType = TRANSFORMSOURCE_World;
        View->TransformType = TRANSFORM_Tangent;
        return View;
    }

    UMaterialExpressionCustom* WindowShader(const TCHAR* Source) {
        auto* Shader = Node<UMaterialExpressionCustom>();
        Shader->Description = Source;
        Shader->OutputType = CMOT_Float3;
        const FString File = FPaths::ProjectDir() / TEXT("Source/NightspanEditor") / Source;
        if (!FFileHelper::LoadFileToString(Shader->Code, *File)) {
            UE_LOG(LogAuthorCity, Error, TEXT("Missing window shader %s"), *File);
            Connected = false;
        }
        Shader->Inputs.Reset();
        ShaderInput(Shader,TEXT("WindowUV"),UV(0));
        ShaderInput(Shader,TEXT("ToEye"),TangentEye());
        return Shader;
    }

    void ShaderInput(UMaterialExpressionCustom* Shader, FName Name, Expr* Value) {
        auto& Pin = Shader->Inputs.AddDefaulted_GetRef();
        Pin.InputName = Name;
        Pin.Input.Connect(0,Value);
    }

    Expr* Facade(bool Housing, UTexture2D* Schedule, Expr* Fabric, Expr* Grain, Expr* Relief,
                 Expr* Porosity, Expr* FineNormal, Expr*& Emission, Expr*& Roughness, Expr*& Metallic) {
        auto* Shader = WindowShader(TEXT("Facade.ush"));
        auto* Kind = Node<UMaterialExpressionConstant>();
        Kind->R = Housing ? 1.f : 0.f;
        ShaderInput(Shader,TEXT("Housing"),Kind);
        ShaderInput(Shader,TEXT("Fabric"),Fabric);
        ShaderInput(Shader,TEXT("Grain"),Grain);
        ShaderInput(Shader,TEXT("FineNormal"),FineNormal);
        ShaderInput(Shader,TEXT("Relief"),Relief);
        ShaderInput(Shader,TEXT("Porosity"),Porosity);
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
        for (const TCHAR* Name : {TEXT("WindowLight"),TEXT("WindowFinish"),TEXT("WindowNormal")}) {
            auto& Pin = Shader->AdditionalOutputs.AddDefaulted_GetRef();
            Pin.OutputName = Name;
            Pin.OutputType = CMOT_Float3;
        }
        Shader->RebuildOutputs();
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
        Output(MP_AmbientOcclusion,Components(2,false,false,true));
        Output(MP_Normal,Components(3,true,true,true));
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
        Expr* WavesNormal = Add(Scale(Wind, .62f), Scale(Ripples, .38f));
        // Hydrant pools share this slot with smoother UV1 finishes.
        Expr* Strength = Multiply(Roughness, Offset(Scale(Chop, 2.f), 1.85f));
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
    // In UE spot projection U goes up, V goes right. The light has a 42 degree cone and sits 1.2 m above the road.
    // Every ray below the horizon meets the road at one distance. That distance sets its strength.
    Beam->Code =
        TEXT("float2 ray = (BeamUV * 2.0 - 1.0) * tan(radians(42.0));\n")
        TEXT("float reach = 1.2 / max(-ray.x, 0.001);\n")
        TEXT("float pool = smoothstep(1.5, 6.0, reach) * (1.0 - smoothstep(20.0, 65.0, reach)) * min(reach / 10.0, 1.0);\n")
        TEXT("float stray = 0.02 * (1.0 - smoothstep(0.05, 0.35, ray.x));\n")
        TEXT("return max(pool, stray) * (1.0 - smoothstep(0.15, 1.0, abs(ray.y)));");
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

bool BuildMaterial(UMaterial* Material, Surface Slot, const TMap<FString, UTexture2D*>& Textures) {
    const bool Letters = Slot == Surface::Letters;
    const bool Foliage = Slot == Surface::Foliage;
    const bool Spill = Slot == Surface::Spill;
    const bool Sky = Slot == Surface::Sky;
    const bool Display = Slot == Surface::Display;
    const bool Shade = Slot == Surface::Shade;
    const bool Unlit = Spill || Sky || Display || Shade;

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
        Expr* Puff = G.Torn(Textures.FindChecked(TEXT("Torn")), Tint, Shade);
        Emission = G.Mask(Puff, true);
        G.Output(MP_Opacity, G.Mask(Puff, false));
    }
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
            Expr* Room = G.WindowShader(TEXT("Rooms.ush"));
            Emission = G.Multiply(Emission, G.Scale(Room, 2.8f));
            Base = G.Multiply(G.Scale(Room, .30f), Tint);
        }

        for (const TileRecipe& Tile : Tiles) {
            if (Slot != Tile.Slot) continue;
            const FString Stem(Tile.Stem);
            Expr* Coord = G.UV(0);
            const bool Facade = Slot==Surface::FacadeA || Slot==Surface::FacadeB;
            Expr* Height = nullptr;
            if (UTexture2D* Texture = Textures.FindRef(Stem + TEXT("_Height"))) {
                Height = G.Channel(G.Sample(Texture,Coord));
                if (!Facade) {
                    auto* Offset = G.Node<UMaterialExpressionBumpOffset>();
                    Offset->Coordinate.Connect(0,Coord);
                    Offset->Height.Connect(0,Height);
                    Offset->HeightRatio = Slot==Surface::Rock ? .009f : Slot==Surface::Metal ? .003f : .0025f;
                    Offset->ReferencePlane = .50f;
                    Coord = Offset;
                }
            }
            // From afar a hillside of 3 m tiles turns into a net. Blend them into a 26 m
            // cut that still meets itself at every 128 m cell boundary.
            const bool Ground = Slot==Surface::Rock || Slot==Surface::Concrete;
            Expr* Broad = Ground ? G.Turned(Slot==Surface::Rock ? 1.f/10 : 5.f/32) : nullptr;
            Expr* Distance = Ground ? G.Afar(20,90) : nullptr;
            auto Read = [&](UTexture2D* Texture) -> Expr* {
                Expr* Near = G.Sample(Texture,Coord);
                return Ground ? G.Blend(Near,G.Sample(Texture,Broad),Distance) : Near;
            };
            Expr* AO = nullptr;
            if (UTexture2D* Texture = Textures.FindRef(Stem + TEXT("_AO"))) AO = G.Channel(Read(Texture));
            Expr* Color = Read(Textures.FindChecked(Stem + TEXT("_Color")));
            Expr* Normal = Read(Textures.FindChecked(Stem + TEXT("_Normal")));
            UTexture2D* RoughTile = Textures.FindChecked(Stem + TEXT("_Roughness"));
            Expr* Grain = G.Channel(Read(RoughTile));
            if (Facade) {
                check(Height);
                UTexture2D* Schedule = Textures.FindChecked(Stem + TEXT("_Windows"));
                Base = G.Multiply(Tint, G.Facade(Slot==Surface::FacadeA, Schedule, Color, Grain,
                                                Height, AO ? AO : Height, Normal, Emission, Roughness, Metallic));
                break;
            }
            Base = G.Saturate(G.Multiply(Tint, G.Offset(G.Scale(Color, Tile.ColorGain), Tile.ColorFloor)));
            if (AO) {
                G.Output(MP_AmbientOcclusion, G.Offset(G.Scale(AO,.82f),.18f));
                Base = G.Multiply(Base, G.Offset(G.Scale(AO,Slot==Surface::Rock ? .45f : .22f),
                                                  Slot==Surface::Rock ? .55f : .78f));
            }
            Roughness = G.Add(Roughness, G.Scale(G.Offset(Grain, -Tile.MeanRoughness), Tile.RoughnessGain));

            Expr* Relief = nullptr;
            Expr* Wet = nullptr;
            if (Slot == Surface::Asphalt || Slot == Surface::Marking || Slot == Surface::Concrete) {
                auto* Rain = G.Node<UMaterialExpressionScalarParameter>();
                Rain->ParameterName = TEXT("RoadWetness");
                Rain->DefaultValue = 1;
                Expr* Shelter = G.Channel(G.UV(2), true);
                Wet = G.Multiply(Rain, G.Offset(G.Scale(Shelter,-1.f),1.f));
            }
            if (Slot == Surface::Asphalt) {
                // The base projection repeats every 4 m. Pooling repeats every 64 by 32 m,
                // preserving continuity at 128 m cell boundaries even with local UVs.
                auto* Runoff = G.Sample(RoughTile, G.UV(0, 1.f / 16, 1.f / 8));
                // Preserve the 50 by 25 cm runoff footprint on the 4K tile.
                Runoff->MipValueMode = TMVM_MipLevel;
                Runoff->AutomaticViewMipBias = false;
                Runoff->ConstMipValue = 5;
                // Rough aggregate, tire scuffs and repairs break through the film first.
                // Keep their UV1 finish even where the water flattens the normal.
                Expr* Variation = G.Scale(G.Offset(G.Channel(Runoff), -Tile.MeanRoughness), 32.f);
                // Bring back the broad dry aggregate at driving distance.
                // It follows the same drainage map and disappears under rain.
                Expr* Patch = G.Offset(G.Saturate(G.Offset(Variation,.5f)),-.5f);
                Expr* DryPatch = G.Multiply(Patch,G.Offset(G.Scale(Wet,-1.f),1.f));
                Base = G.Multiply(Base,G.Offset(G.Scale(DryPatch,.16f),1.f));
                Expr* Exposed = G.Saturate(G.Add(Roughness, Variation));
                Expr* Pools = G.AtLeast(G.Add(Roughness, G.Scale(G.Offset(Exposed, -1.f), .29f)), .10f);
                Expr* Dry = G.Offset(G.Scale(Roughness, .6f), .49f);
                Roughness = G.Blend(Dry, Pools, Wet);
                Expr* Covered = G.Multiply(G.Offset(Exposed, -1.f), Wet);
                Relief = G.Offset(G.Scale(Covered, .85f), 1.f);
                Base = G.Multiply(Base, G.Add(G.Offset(G.Scale(Wet, -.48f), 1.48f), G.Scale(Covered, .18f)));
            } else if (Slot == Surface::Marking) {
                // Match the road's 4 m projection. Exposed aggregate and cracks
                // interrupt the pigment and its return, fading out in coarse mips.
                auto* RoadUV = G.Node<UMaterialExpressionMultiply>();
                RoadUV->A.Connect(1, G.Node<UMaterialExpressionWorldPosition>()); // XY in centimeters
                RoadUV->ConstB = 1.f / 400;
                Expr* Grit = G.Channel(G.Sample(Textures.FindChecked(TEXT("Asphalt_Roughness")), RoadUV));
                Expr* Wear = G.Add(G.Offset(Grit, -AsphaltMeanRoughness), G.Scale(G.Offset(Grain, -Tile.MeanRoughness), .5f));
                Expr* Coverage = G.Offset(G.Scale(G.Saturate(G.Scale(Wear, 7.f)), -.7f), 1.f);
                Roughness = G.Blend(G.Offset(G.Scale(Roughness,.55f), .36f), Roughness, Wet);
                Base = G.Multiply(Base, Coverage);
                Emission = G.Multiply(Emission, Coverage);
            } else if (Slot == Surface::Concrete) {
                // Rain darkens and polishes whatever faces the sky. Walls and soffits stay as they are.
                auto* Up = G.Node<UMaterialExpressionComponentMask>();
                Up->R = Up->G = Up->A = false;
                Up->B = true;
                Up->Input.Connect(0, G.Node<UMaterialExpressionVertexNormalWS>());
                Expr* Soaked = G.Multiply(Wet, G.Saturate(G.Offset(G.Scale(Up, 5.f), -4.f)));
                Base = G.Multiply(Base, G.Offset(G.Scale(Soaked, -.42f), 1.f));
                Roughness = G.Multiply(Roughness, G.Offset(G.Scale(Soaked, -.45f), 1.f));
            }
            G.Output(MP_Normal, G.Normal(Normal, Tile.NormalStrength, Relief));
            break;
        }
        if (Slot == Surface::Water) {
            G.Waves(Textures.FindChecked(TEXT("HarborWaves")), Textures.FindChecked(TEXT("HarborFlow")),
                    Roughness, Metallic);
        }
        if (Slot == Surface::Paint) {
            G.Output(MP_CustomData0, G.Offset(G.Scale(Metallic, .1f), .62f));
            G.Output(MP_CustomData1, G.Scale(Roughness, .55f));
            // Broaden reflections from the base paint independently of the
            // polished clear coat. Buildings and traffic use the default.
            auto* BaseOffset = G.Node<UMaterialExpressionScalarParameter>();
            BaseOffset->ParameterName = TEXT("BaseRoughnessOffset");
            BaseOffset->DefaultValue = 0.f;
            Roughness = G.Add(Roughness, BaseOffset);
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
            Environment->MipValueMode = TMVM_MipLevel;
            Environment->MipValue.Connect(0,G.Scale(G.Saturate(Roughness),4.25f));
            auto* Strength = G.Node<UMaterialExpressionScalarParameter>();
            Strength->ParameterName = TEXT("StreetStrength");
            Strength->DefaultValue = 0.f;
            auto* Rim = G.Node<UMaterialExpressionFresnel>();
            Rim->Exponent = Slot == Surface::Glass ? 4.65f : 3.25f;
            Rim->BaseReflectFraction = Slot == Surface::Glass ? .085f : .135f;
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
        const bool Apartments = Tile.Slot == Surface::FacadeA;
        const bool Facade = Apartments || Tile.Slot == Surface::FacadeB;
        FImage Color, Roughness;
        if (!Import(Stem + TEXT("_Color"), TC_Default, false, Facade ? &Color : nullptr) ||
            !Import(Stem + TEXT("_Normal"), TC_Normalmap) ||
            !Import(Stem + TEXT("_Roughness"), TC_Grayscale, false, Apartments ? &Roughness : nullptr)) return 1;
        if ((Facade || Tile.Slot==Surface::Rock || Tile.Slot==Surface::Metal || Tile.Slot==Surface::Concrete) &&
            !Import(Stem + TEXT("_Height"),TC_Grayscale)) return 1;
        if ((Apartments || Tile.Slot==Surface::Rock || Tile.Slot==Surface::Asphalt) &&
            !Import(Stem + TEXT("_AO"),TC_Grayscale)) return 1;
        if (Facade) {
            FImage Mask;
            const FString Name = Stem + TEXT("_Windows");
            if (!FacadeMask(Tile.Slot, Color, Roughness, Mask) ||
                !RegisterTexture(Name, TextureFromImage(Name, Mask, TC_Grayscale))) return 1;
        }
    }
    if (!Import(TEXT("Letters"), TC_Grayscale, true) ||
        !Import(TEXT("Campaigns"), TC_Default) ||
        !Import(TEXT("Foliage"), TC_Default)) return 1;
    UTexture2D* Clouds = CloudTexture();
    if (!Clouds) return 1;
    Textures.Add(TEXT("Clouds"), Clouds);
    Assets.Add(Clouds);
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
    for (int32 Index = 0; Index < static_cast<int32>(Surface::Count); ++Index) {
        UMaterial* Material = OpenAsset<UMaterial>(FString::Printf(TEXT("M_NS_%d"), Index));
        if (!Material || !BuildMaterial(Material, static_cast<Surface>(Index), Textures)) return 1;
        Assets.Add(Material);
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

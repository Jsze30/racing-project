#include "Host/NSPresentation.h"

#include "SceneViewExtension.h"

// Unreal's Metal command buffers are only reachable when the engine is part of
// the program, so the editor keeps the engine's own upscaler.
#if IS_MONOLITHIC
#include "IMetalDynamicRHI.h"
#include "MetalRHIContext.h"
#include "MetalCommandBuffer.h"
#include "RenderGraphBuilder.h"
#include "TemporalUpscaler.h"
THIRD_PARTY_INCLUDES_START
#import <MetalFX/MetalFX.h>
THIRD_PARTY_INCLUDES_END

BEGIN_SHADER_PARAMETER_STRUCT(FNightspanUpscalePass, )
    RDG_TEXTURE_ACCESS(Color, ERHIAccess::SRVCompute)
    RDG_TEXTURE_ACCESS(Depth, ERHIAccess::SRVCompute)
    RDG_TEXTURE_ACCESS(Velocity, ERHIAccess::SRVCompute)
    RDG_TEXTURE_ACCESS(Adaptation, ERHIAccess::SRVCompute)
    RDG_TEXTURE_ACCESS(Distance, ERHIAccess::UAVCompute)
    RDG_TEXTURE_ACCESS(Motion, ERHIAccess::UAVCompute)
    RDG_TEXTURE_ACCESS(Exposure, ERHIAccess::UAVCompute)
    RDG_TEXTURE_ACCESS(Output, ERHIAccess::UAVCompute)
END_SHADER_PARAMETER_STRUCT()

namespace night::host {
namespace {
using UE::Renderer::Private::ITemporalUpscaler;

constexpr const TCHAR* Name = TEXT("MetalFX");
// The picture never gets smaller than half (applyQuality), and Apple's upscaler is sharper the less it has to allow for.
constexpr float LargestScale = 2.1f;

// Unreal stores motion only where something moves by itself. Everywhere else
// the camera caused it, which depth and the last two cameras tell exactly.
NSString* const PrepareSource = @R"(
#include <metal_stdlib>
using namespace metal;
struct View { float4x4 clipToPrevious; float2 size; };
kernel void prepare(texture2d<float, access::read> depth [[texture(0)]],
                    texture2d<float, access::read> velocity [[texture(1)]],
                    texture2d<float, access::read> adaptation [[texture(2)]],
                    texture2d<float, access::write> distance [[texture(3)]],
                    texture2d<float, access::write> motion [[texture(4)]],
                    texture2d<float, access::write> exposure [[texture(5)]],
                    constant View& view [[buffer(0)]],
                    uint2 pixel [[thread_position_in_grid]]) {
    const float z = depth.read(pixel).x;
    const float2 clip = ((float2(pixel) + .5) / view.size * 2 - 1) * float2(1, -1);
    const float4 previous = view.clipToPrevious * float4(clip, z, 1);
    float2 moved = clip - previous.xy / previous.w;
    const float2 stored = velocity.read(pixel).xy;
    if (stored.x > 0) {
        const float2 root = (stored - 32767. / 65535.) / (.499 * .5);
        moved = root * abs(root) * .5;
    }
    distance.write(z, pixel);
    motion.write(float4(moved * view.size * float2(-.5, .5), 0, 0), pixel);
    if (all(pixel == 0)) exposure.write(adaptation.read(pixel), pixel);
}
)";

struct alignas(16) View {
    FMatrix44f clipToPrevious;
    FVector2f size;
};

struct Picture {
    FRHITexture *color, *depth, *velocity, *adaptation, *distance, *motion, *exposure, *output;
    View view;
    FVector2f jitter;
    float preExposure;
    bool cut;
};

id<MTLTexture> native(const FRHITexture* texture) {
    return (__bridge id<MTLTexture>)texture->GetNativeResource();
}

// Lives as long as any picture that uses it. Pictures reach it in order, from whichever thread Unreal records them on.
class Scaler {
    FCriticalSection guard;
    id<MTLComputePipelineState> prepare = nil;
    id<MTLFXTemporalScaler> scaler = nil;

    void build(id<MTLDevice> device, id<MTLTexture> color, id<MTLTexture> distance,
               id<MTLTexture> motion, id<MTLTexture> output) {
        auto* wanted = [[MTLFXTemporalScalerDescriptor alloc] init];
        wanted.colorTextureFormat = color.pixelFormat;
        wanted.depthTextureFormat = distance.pixelFormat;
        wanted.motionTextureFormat = motion.pixelFormat;
        wanted.outputTextureFormat = output.pixelFormat;
        wanted.inputWidth = color.width;
        wanted.inputHeight = color.height;
        wanted.outputWidth = output.width;
        wanted.outputHeight = output.height;
        // Unreal rounds its render targets up, so the picture can be smaller than its texture.
        wanted.inputContentPropertiesEnabled = YES;
        wanted.inputContentMinScale = 1;
        wanted.inputContentMaxScale = LargestScale;
        [scaler release];
        scaler = [wanted newTemporalScalerWithDevice:device];
        [wanted release];
    }

public:
    std::atomic<bool> works = true;

    ~Scaler() {
        [prepare release];
        [scaler release];
    }

    void encode(FMetalRHICommandContext& context, Picture picture) {
        FScopeLock lock(&guard);
        @autoreleasepool {
            // Both steps need a command buffer without an open pass. End Unreal's buffer and continue in a new one.
            context.GetCurrentCommandBuffer();
            context.EndCommandBuffer();
            context.GetStateCache().ResetBindings();
            auto buffer = (__bridge id<MTLCommandBuffer>)context.GetCurrentCommandBuffer()->GetMTLCmdBuffer();
            const auto color = native(picture.color), distance = native(picture.distance),
                       motion = native(picture.motion), output = native(picture.output);

            if (!prepare) {
                NSError* error = nil;
                id<MTLLibrary> library = [buffer.device newLibraryWithSource:PrepareSource options:nil error:&error];
                id<MTLFunction> function = [library newFunctionWithName:@"prepare"];
                if (function) prepare = [buffer.device newComputePipelineStateWithFunction:function error:&error];
                [function release];
                [library release];
                if (!prepare) UE_LOG(LogTemp, Error, TEXT("Nightspan upscaler: %s"), *FString(error.localizedDescription));
            }
            if (scaler.inputWidth != color.width || scaler.inputHeight != color.height ||
                scaler.outputWidth != output.width || scaler.outputHeight != output.height ||
                scaler.colorTextureFormat != color.pixelFormat) {
                build(buffer.device, color, distance, motion, output);
                picture.cut = true;
            }
            if (!prepare || !scaler) {
                works = false; // The engine's own upscaler takes over with the next picture.
                return;
            }

            const NSUInteger width = NSUInteger(picture.view.size.X), height = NSUInteger(picture.view.size.Y);
            id<MTLComputeCommandEncoder> pass = [buffer computeCommandEncoder];
            [pass setComputePipelineState:prepare];
            [pass setTexture:native(picture.depth) atIndex:0];
            [pass setTexture:native(picture.velocity) atIndex:1];
            [pass setTexture:native(picture.adaptation) atIndex:2];
            [pass setTexture:distance atIndex:3];
            [pass setTexture:motion atIndex:4];
            [pass setTexture:native(picture.exposure) atIndex:5];
            [pass setBytes:&picture.view length:sizeof(View) atIndex:0];
            [pass dispatchThreads:MTLSizeMake(width, height, 1) threadsPerThreadgroup:MTLSizeMake(8, 8, 1)];
            [pass endEncoding];

            scaler.colorTexture = color;
            scaler.depthTexture = distance;
            scaler.motionTexture = motion;
            scaler.exposureTexture = native(picture.exposure);
            scaler.outputTexture = output;
            scaler.inputContentWidth = width;
            scaler.inputContentHeight = height;
            scaler.motionVectorScaleX = 1;
            scaler.motionVectorScaleY = 1;
            scaler.jitterOffsetX = picture.jitter.X;
            scaler.jitterOffsetY = picture.jitter.Y;
            scaler.preExposure = picture.preExposure;
            scaler.depthReversed = YES;
            scaler.reset = picture.cut;
            [scaler encodeToCommandBuffer:buffer];
            // Unreal's buffers don't keep what they use alive.
            id<MTLFXTemporalScaler> used = scaler;
            id<MTLComputePipelineState> step = prepare;
            [buffer addCompletedHandler:^(id<MTLCommandBuffer>) { (void)used; (void)step; }];
        }
    }
};

class LastPicture final : public ITemporalUpscaler::IHistory, public TRefCountingMixin<LastPicture> {
    using Count = TRefCountingMixin<LastPicture>;

public:
    const FViewMatrices camera;

    explicit LastPicture(const FViewMatrices& camera) : camera(camera) {}
    const TCHAR* GetDebugName() const override { return Name; }
    uint64 GetGPUSizeBytes() const override { return 0; }
    void AddRef() const override { Count::AddRef(); }
    FReturnedRefCountValue Release() const override { return Count::Release(); }
    FReturnedRefCountValue GetRefCount() const override { return Count::GetRefCount(); }
};

class Upscaler final : public ITemporalUpscaler {
    TSharedRef<Scaler> scaler;

public:
    explicit Upscaler(TSharedRef<Scaler> scaler) : scaler(scaler) {}
    const TCHAR* GetDebugName() const override { return Name; }
    float GetMinUpsampleResolutionFraction() const override { return 1 / LargestScale; }
    float GetMaxUpsampleResolutionFraction() const override { return 1; }
    ITemporalUpscaler* Fork_GameThread(const FSceneViewFamily&) const override { return new Upscaler(scaler); }

    FOutputs AddPasses(FRDGBuilder& graph, const FSceneView& view, const FInputs& in) const override {
        const auto* last = static_cast<const LastPicture*>(in.PrevHistory.GetReference());
        const bool cut = !last || view.bCameraCut;
        const FViewMatrices &now = view.ViewMatrices, &then = cut ? now : last->camera;
        // The same steps as the engine's own ClipToPrevClip.
        const FMatrix clipToPrevious =
            now.ComputeInvProjectionNoAAMatrix() * now.GetTranslatedViewMatrix().GetTransposed() *
            FTranslationMatrix(then.GetPreViewTranslation() - now.GetPreViewTranslation()) *
            then.GetTranslatedViewMatrix() * then.ComputeProjectionNoAAMatrix();

        const auto create = [&](FIntPoint size, EPixelFormat format, const TCHAR* name) {
            return graph.CreateTexture(FRDGTextureDesc::Create2D(size, format, FClearValueBinding::Black,
                TexCreate_ShaderResource | TexCreate_UAV | TexCreate_RenderTargetable), name);
        };
        const FIntPoint extent = in.SceneColor.Texture->Desc.Extent;
        auto* pass = graph.AllocParameters<FNightspanUpscalePass>();
        pass->Color = in.SceneColor.Texture;
        pass->Depth = in.SceneDepth.Texture;
        pass->Velocity = in.SceneVelocity.Texture;
        pass->Adaptation = in.EyeAdaptationTexture;
        pass->Distance = create(extent, PF_R32_FLOAT, TEXT("Nightspan.Distance"));
        pass->Motion = create(extent, PF_G16R16F, TEXT("Nightspan.Motion"));
        pass->Exposure = create(FIntPoint(1, 1), PF_R16F, TEXT("Nightspan.Exposure"));
        pass->Output = create(in.OutputViewRect.Size(), PF_FloatR11G11B10, TEXT("Nightspan.Upscaled"));

        const View geometry{FMatrix44f(clipToPrevious), FVector2f(in.SceneColor.ViewRect.Size())};
        graph.AddPass(RDG_EVENT_NAME("MetalFX"), pass, ERDGPassFlags::Compute | ERDGPassFlags::NeverCull,
            [pass, scaler = scaler, geometry, jitter = in.TemporalJitterPixels, preExposure = in.PreExposure, cut]
            (FRHICommandList& commands) {
                const Picture picture{
                    pass->Color->GetRHI(), pass->Depth->GetRHI(), pass->Velocity->GetRHI(), pass->Adaptation->GetRHI(),
                    pass->Distance->GetRHI(), pass->Motion->GetRHI(), pass->Exposure->GetRHI(), pass->Output->GetRHI(),
                    geometry, jitter, preExposure, cut};
                commands.EnqueueLambda([scaler, picture](FRHICommandListBase& list) {
                    scaler->encode(FMetalRHICommandContext::Get(list), picture);
                });
            });

        FOutputs out;
        out.FullRes = FScreenPassTexture(pass->Output, in.OutputViewRect);
        out.NewHistory = new LastPicture(now);
        return out;
    }
};

class UpscaleExtension final : public FSceneViewExtensionBase {
    TSharedRef<Scaler> scaler = MakeShared<Scaler>();

public:
    using FSceneViewExtensionBase::FSceneViewExtensionBase;

    // The mirrors and captures keep their own cheaper settings.
    void BeginRenderViewFamily(FSceneViewFamily& family) override {
        const FSceneView* view = family.Views.Num() == 1 ? family.Views[0] : nullptr;
        if (view && view->State && !view->bIsSceneCapture && !view->bIsPlanarReflection && scaler->works &&
            view->PrimaryScreenPercentageMethod == EPrimaryScreenPercentageMethod::TemporalUpscale)
            family.SetTemporalUpscalerInterface(new Upscaler(scaler));
    }
};
} // namespace

TSharedPtr<ISceneViewExtension> createUpscaler() {
    if (!IsRHIMetal() || ![MTLFXTemporalScalerDescriptor supportsDevice:(__bridge id<MTLDevice>)GetIMetalDynamicRHI()->RHIGetDevice()])
        return nullptr;
    return FSceneViewExtensions::NewExtension<UpscaleExtension>();
}
} // namespace night::host
#else
TSharedPtr<ISceneViewExtension> night::host::createUpscaler() { return nullptr; }
#endif

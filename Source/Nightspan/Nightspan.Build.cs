using UnrealBuildTool;

public class Nightspan : ModuleRules
{
    public Nightspan(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.NoPCHs;
        bUseUnity = false;
        IWYUSupport = IWYUSupport.None;
        PublicIncludePaths.Add(ModuleDirectory);
        if (Target.Platform == UnrealTargetPlatform.Mac)
        {
            PublicAdditionalLibraries.Add(System.IO.Path.Combine(
                Target.ProjectFile!.Directory.FullName, "Intermediate", "Phone", "release", "libnightspan_phone.a"));
            PublicFrameworks.AddRange(new[] { "Security", "CoreFoundation", "SystemConfiguration", "MetalFX", "IOKit", "GameController", "AppKit", "Accelerate", "CoreAudio", "ImageIO" });
            // The upscaler records into the command buffer Unreal is filling.
            PrivateIncludePathModuleNames.Add("MetalRHI");
            PrivateIncludePaths.Add(System.IO.Path.Combine(EngineDirectory, "Source/Runtime/Apple/MetalRHI/Private"));
            AddEngineThirdPartyPrivateStaticDependencies(Target, "MetalCPP", "MetalShaderConverter");
        }
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent" });
        PrivateDependencyModuleNames.AddRange(new[] { "RHI", "RHICore", "RenderCore", "Renderer", "Slate", "SlateCore", "ApplicationCore", "AudioMixer", "HTTP" });
        if (Target.Configuration == UnrealTargetConfiguration.Development && Target.Type == TargetType.Game)
            PrivateDependencyModuleNames.AddRange(new[] { "SignalProcessing", "NonRealtimeAudioRenderer" });
    }
}

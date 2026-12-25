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
            PublicFrameworks.AddRange(new[] { "Security", "CoreFoundation", "SystemConfiguration" });
        }
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent" });
        PrivateDependencyModuleNames.AddRange(new[] { "RHI", "RenderCore", "Slate", "SlateCore", "ApplicationCore", "AudioMixer", "HTTP" });
        if (Target.Configuration == UnrealTargetConfiguration.Development && Target.Type == TargetType.Game)
            PrivateDependencyModuleNames.AddRange(new[] { "SignalProcessing", "NonRealtimeAudioRenderer" });
    }
}

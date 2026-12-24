using UnrealBuildTool;

public class Nightspan : ModuleRules
{
    public Nightspan(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.NoPCHs;
        bUseUnity = false;
        IWYUSupport = IWYUSupport.None;
        PublicIncludePaths.Add(ModuleDirectory);
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent" });
        PrivateDependencyModuleNames.AddRange(new[] { "RHI", "RenderCore", "Slate", "SlateCore", "ApplicationCore", "AudioMixer" });
        if (Target.Configuration == UnrealTargetConfiguration.Development && Target.Type == TargetType.Game)
            PrivateDependencyModuleNames.AddRange(new[] { "SignalProcessing", "NonRealtimeAudioRenderer" });
    }
}

using UnrealBuildTool;

public class Nightspan : ModuleRules
{
    public Nightspan(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.NoPCHs;
        bUseUnity = false;
        bEnforceIWYU = false;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "ProceduralMeshComponent" });
        PrivateDependencyModuleNames.AddRange(new[] { "RHI", "RenderCore", "Slate", "SlateCore", "ApplicationCore", "AudioMixer" });
    }
}

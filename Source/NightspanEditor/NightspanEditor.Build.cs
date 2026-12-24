using UnrealBuildTool;

public class NightspanEditor : ModuleRules
{
    public NightspanEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "AssetTools", "AssetRegistry",
            "MaterialEditor", "ImageWrapper", "ImageCore", "RenderCore", "RHI", "Projects", "Nightspan"
        });
    }
}

using UnrealBuildTool;

public class NightspanEditorTarget : TargetRules
{
    public NightspanEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.AddRange(new[] { "Nightspan", "NightspanEditor" });
    }
}

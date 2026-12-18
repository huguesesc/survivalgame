using UnrealBuildTool;

public class SurvivalGameEditorTarget : TargetRules
{
    public SurvivalGameEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_5;
        ExtraModuleNames.Add("SurvivalGame");
    }
}

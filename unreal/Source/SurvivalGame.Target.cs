using UnrealBuildTool;

public class SurvivalGameTarget : TargetRules
{
    public SurvivalGameTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_5;
        ExtraModuleNames.Add("SurvivalGame");
    }
}

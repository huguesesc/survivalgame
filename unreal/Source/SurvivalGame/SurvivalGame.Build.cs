using System.IO;
using UnrealBuildTool;

public class SurvivalGame : ModuleRules
{
    public SurvivalGame(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        bEnableExceptions = true;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "EnhancedInput" });
        PrivateDependencyModuleNames.Add("InputCore");

        // Same VS 2022 x64 toolset and release CRT as the Development targets.
        // See unreal/README.md for the CMake step. Never link the Linux archive.
        if (Target.Platform != UnrealTargetPlatform.Win64 || Target.bDebugBuildsActuallyUseDebugCRT)
        {
            throw new BuildException("SurvivalGame requires a Win64 release-CRT survival_core build.");
        }
        string Repo = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", ".."));
        PublicIncludePaths.Add(Path.Combine(Repo, "core", "survival_core", "include"));
        PublicAdditionalLibraries.Add(Path.Combine(Repo, "build", "core-win64", "Release", "survival_core.lib"));
    }
}

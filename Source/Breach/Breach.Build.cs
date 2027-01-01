using UnrealBuildTool;

public class Breach : ModuleRules
{
    public Breach(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "AIModule", "NavigationSystem", "Json", "JsonUtilities", "ProceduralMeshComponent", "CascadeRuntime" });
        RuntimeDependencies.Add("$(ProjectDir)/Content/BreachMapV2/catalog.json", StagedFileType.NonUFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/BreachVisuals/Icons/...", StagedFileType.NonUFS);
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "DeveloperSettings", "Engine", "InputCore", "UMG" });
    }
}

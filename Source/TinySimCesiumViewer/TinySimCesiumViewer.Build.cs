using UnrealBuildTool;

public class TinySimCesiumViewer : ModuleRules
{
    public TinySimCesiumViewer(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(
            new[]
            {
                "Core",
                "CoreUObject",
                "Engine",
                "InputCore",
                "CesiumRuntime"
            });

        PrivateDependencyModuleNames.AddRange(
            new[]
            {
                "Json",
                "JsonUtilities",
                "Networking",
                "Sockets"
            });
    }
}

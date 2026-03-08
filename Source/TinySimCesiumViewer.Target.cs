using UnrealBuildTool;
using System.Collections.Generic;

public class TinySimCesiumViewerTarget : TargetRules
{
    public TinySimCesiumViewerTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V6;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_7;
        ExtraModuleNames.Add("TinySimCesiumViewer");
    }
}

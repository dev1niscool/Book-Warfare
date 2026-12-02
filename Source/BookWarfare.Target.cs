using UnrealBuildTool;
using System.Collections.Generic;

public class BookWarfareTarget : TargetRules
{
    public BookWarfareTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("BookWarfare");
    }
}

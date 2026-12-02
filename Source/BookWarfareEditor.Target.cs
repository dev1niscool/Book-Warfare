using UnrealBuildTool;
using System.Collections.Generic;

public class BookWarfareEditorTarget : TargetRules
{
    public BookWarfareEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("BookWarfare");
    }
}

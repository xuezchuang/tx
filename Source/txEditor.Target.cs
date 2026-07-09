using UnrealBuildTool;
using System.Collections.Generic;

public class txEditorTarget : TargetRules
{
	public txEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("GameClient");
	}
}

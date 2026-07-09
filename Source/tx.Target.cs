using UnrealBuildTool;
using System.Collections.Generic;

public class txTarget : TargetRules
{
	public txTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("GameClient");
	}
}

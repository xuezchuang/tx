// Copyright Snow. All Rights Reserved.

using UnrealBuildTool;

public class SnowUMGToolset : ModuleRules
{
	public SnowUMGToolset(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"ToolsetRegistry",
			});

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Engine",
				"ImageCore",
				"Json",
				"JsonUtilities",
				"ModelContextProtocol",
				"RenderCore",
				"RHI",
				"Slate",
				"SlateCore",
				"UMG",
				"UMGEditor",
				"UnrealEd",
			});
	}
}

using UnrealBuildTool;

public class GameClient : ModuleRules
{
	public GameClient(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameCore",
			"GameProtocol",
			"UMG",
			"Slate",
			"SlateCore",
			"Sockets"
		});
	}
}

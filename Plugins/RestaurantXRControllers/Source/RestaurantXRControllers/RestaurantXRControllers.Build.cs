using UnrealBuildTool;

public class RestaurantXRControllers : ModuleRules
{
	public RestaurantXRControllers(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"OpenXRHMD",
		});

		AddEngineThirdPartyPrivateStaticDependencies(Target, "OpenXR");
	}
}

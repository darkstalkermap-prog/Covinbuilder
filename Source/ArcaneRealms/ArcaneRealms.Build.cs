using UnrealBuildTool;

public class ArcaneRealms : ModuleRules
{
	public ArcaneRealms(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"AssetRegistry",
			"ProceduralMeshComponent",
			"RHI",
			"RenderCore"
		});

		// Lets headers be included as "World/WWTerrain.h" etc.
		PublicIncludePaths.Add(ModuleDirectory);
	}
}

using UnrealBuildTool;

public class ArcaneRealms : ModuleRules
{
	public ArcaneRealms(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Each source file compiles on its own. In a unity build the files' private helpers
		// (several files have their own ToF / Env / Forest) clash once they are merged.
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"ApplicationCore",
			"ImageWrapper",
			"AssetRegistry",
			"ProceduralMeshComponent",
			"RHI",
			"RenderCore",
			"UMG",
			"Slate",
			"SlateCore",
			"HairStrandsCore"
		});

		// Lets headers be included as "World/WWTerrain.h" etc.
		PublicIncludePaths.Add(ModuleDirectory);
	}
}

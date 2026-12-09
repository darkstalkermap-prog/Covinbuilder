using UnrealBuildTool;

public class ArcaneRealmsTarget : TargetRules
{
	public ArcaneRealmsTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("ArcaneRealms");
	}
}

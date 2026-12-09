using UnrealBuildTool;

public class ArcaneRealmsEditorTarget : TargetRules
{
	public ArcaneRealmsEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("ArcaneRealms");
	}
}

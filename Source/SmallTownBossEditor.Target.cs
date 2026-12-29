using UnrealBuildTool;

public class SmallTownBossEditorTarget : TargetRules
{
	public SmallTownBossEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("SmallTownBoss");
	}
}

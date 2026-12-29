using UnrealBuildTool;

public class SmallTownBossTarget : TargetRules
{
	public SmallTownBossTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("SmallTownBoss");
	}
}

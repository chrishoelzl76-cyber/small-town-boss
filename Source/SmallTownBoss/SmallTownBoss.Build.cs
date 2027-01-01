using UnrealBuildTool;

public class SmallTownBoss : ModuleRules
{
	public SmallTownBoss(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "AssetRegistry", "Slate", "SlateCore", "MediaAssets", "ProceduralMeshComponent", "MeshDescription", "StaticMeshDescription" });
	}
}

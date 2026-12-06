using UnrealBuildTool;

public class MCP_Test : ModuleRules
{
	public MCP_Test(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		// Each .cpp has its own anonymous-namespace helpers (colours, console commands); unity builds
		// merge files and make those names collide, so compile every file on its own.
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "UMG", "Slate", "SlateCore", "Niagara", "ProceduralMeshComponent"
		});
	}
}

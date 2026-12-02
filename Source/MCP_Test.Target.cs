using UnrealBuildTool;

public class MCP_TestTarget : TargetRules
{
	public MCP_TestTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MCP_Test");
	}
}

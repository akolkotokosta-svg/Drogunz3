using UnrealBuildTool;

public class MCP_TestEditorTarget : TargetRules
{
	public MCP_TestEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MCP_Test");
	}
}

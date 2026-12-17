using UnrealBuildTool;

public class TimeTorchEditorTarget : TargetRules
{
	public TimeTorchEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TimeTorch");
	}
}

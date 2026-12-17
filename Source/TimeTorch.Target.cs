using UnrealBuildTool;

public class TimeTorchTarget : TargetRules
{
	public TimeTorchTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("TimeTorch");
	}
}

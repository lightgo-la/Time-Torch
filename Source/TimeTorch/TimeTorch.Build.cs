using UnrealBuildTool;

public class TimeTorch : ModuleRules
{
	public TimeTorch(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Sources live flat in the module folder (plus Tests/), so expose it as an include root.
		PrivateIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"AnimationCore", // legs on kerbs
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"Slate",
			"SlateCore",
			"ApplicationCore", // clipboard
			"RenderCore", // GWhiteTexture
			"RHI", // time of the graphics card, for the choice of the picture
		});
	}
}

// Copyright 2026 kirzo

using UnrealBuildTool;

public class KzCinematics : ModuleRules
{
	public KzCinematics(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"GameplayTags",
				"MovieScene"
			}
			);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"MovieSceneTracks",
				"LevelSequence"
			}
			);

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("SlateCore");
		}
	}
}
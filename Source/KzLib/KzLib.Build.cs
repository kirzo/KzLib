// Copyright 2025 kirzo

using UnrealBuildTool;

public class KzLib : ModuleRules
{
	public KzLib(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"GameplayTags"
			}
			);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore",
				"RenderCore",
				"Projects",
				"NetCore",
				"DeveloperSettings",
				"AssetRegistry"
			}
			);

			PublicDefinitions.Add("KZLIB_PLUGIN_NAME=TEXT(\"KzLib\")");
	}
}
// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class DemoCoEditor : ModuleRules
{
	public DemoCoEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"UnrealEd"
		});
	}
}

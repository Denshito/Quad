// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Quad : ModuleRules
{
	public Quad(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "Paper2D", "PhysicsCore", "UMG", "Slate", "SlateCore" });
	}
}

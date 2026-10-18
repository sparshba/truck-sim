// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class truck : ModuleRules
{
	public truck(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"ChaosVehicles",
			"PhysicsCore",
			"UMG",
			"Slate",
			"Json",
			"JsonUtilities",
			"DeveloperSettings",
			"Landscape",
			"ImageWrapper",
			"PCG"
		});

		PublicIncludePaths.AddRange(new string[] {
			"truck",
			"truck/SportsCar",
			"truck/OffroadCar",
			"truck/Variant_OffRoad",
			"truck/Variant_TimeTrial",
			"truck/Variant_TimeTrial/UI",
			"truck/Sim"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		// editor-only tools (PCG city builder needs brush builders)
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}

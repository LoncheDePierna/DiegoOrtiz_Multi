// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Proyecto : ModuleRules
{
	public Proyecto(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"Niagara",
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
		});
		
		PrivateDependencyModuleNames.AddRange(new string[] { "NavigationSystem" });

		PrivateDependencyModuleNames.Add("PropertyBindingUtils");

		// Battle Simulator: el constructor de assets (StateTree/EQS/mapa) solo existe en el editor.
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] {
				"UnrealEd", "StateTreeEditorModule", "AssetRegistry", "AssetTools", "EditorSubsystem", "LevelEditor"
			});
		}
		
		PublicIncludePaths.AddRange(new string[] {
			"Proyecto",
			"Proyecto/Variant_Horror",
			"Proyecto/Variant_Horror/UI",
			"Proyecto/Variant_Shooter",
			"Proyecto/Variant_Shooter/AI",
			"Proyecto/Variant_Shooter/UI",
			"Proyecto/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}

using UnrealBuildTool;

public class WeightShooter : ModuleRules
{
	public WeightShooter(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",

			// GAS: Health/Stamina/Weapon-actions/Status-effects (see Docs/TechnicalDesignDocument.md Step 2).
			// Added in Milestone 1 rather than retrofitted later, to avoid a mid-project module churn.
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",

			// AI: State Tree + EQS primary AI decision layer (Step 4.13).
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",

			// Replication-heavy structures (FFastArraySerializer, push-model helpers).
			"NetCore",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
		});

		// Route content-asset references through Data Assets / Asset Manager IDs, never hard
		// Content/ paths from C++ - see Docs/TechnicalDesignDocument.md Step 8 dependency rule.
	}
}

using UnrealBuildTool;
using System.Collections.Generic;

// Dedicated server target. Per the technical design (Docs/TechnicalDesignDocument.md, Step 2),
// the dedicated server is the only shipping multiplayer topology - build and test this target
// from Milestone 2 onward, not "later".
public class WeightShooterServerTarget : TargetRules
{
	public WeightShooterServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;

		ExtraModuleNames.AddRange(new string[] { "WeightShooter" });
	}
}

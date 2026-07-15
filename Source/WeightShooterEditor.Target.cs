using UnrealBuildTool;
using System.Collections.Generic;

public class WeightShooterEditorTarget : TargetRules
{
	public WeightShooterEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;

		ExtraModuleNames.AddRange(new string[] { "WeightShooter" });
	}
}

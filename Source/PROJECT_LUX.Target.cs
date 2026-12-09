using UnrealBuildTool;
using System.Collections.Generic;

public class PROJECT_LUXTarget : TargetRules
{
	public PROJECT_LUXTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("PROJECT_LUX");
	}
}

using UnrealBuildTool;
using System.IO;

public class PROJECT_LUX : ModuleRules
{
	public PROJECT_LUX(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"UMG"
		});

		PrivateDependencyModuleNames.AddRange(new[]
		{
			"CascadeRuntime",
			"EnhancedInput",
			"FieldNotification",
			"GameplayTags",
			"InputCore",
			"Niagara",
			"Slate",
			"SlateCore",
			"OnlineBase",
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
			"OnlineSubsystemEOS",
			"VoiceChat"
		});

		string StovePath = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../ThirdParty/StovePCSDK"));
		bool HasStoveSDK = Target.Platform == UnrealTargetPlatform.Win64
			&& File.Exists(Path.Combine(StovePath, "Include/stove_api.h"))
			&& File.Exists(Path.Combine(StovePath, "lib/x64/BaseSDK.lib"))
			&& File.Exists(Path.Combine(StovePath, "dll/x64/BaseSDK.dll"));
		PrivateDefinitions.Add("WITH_STOVE_PCSDK=" + (HasStoveSDK ? "1" : "0"));
		if (HasStoveSDK)
		{
			PrivateIncludePaths.Add(Path.Combine(StovePath, "Include"));
			PublicAdditionalLibraries.Add(Path.Combine(StovePath, "lib/x64/BaseSDK.lib"));
			PublicDelayLoadDLLs.Add("BaseSDK.dll");
			RuntimeDependencies.Add("$(TargetOutputDir)/BaseSDK.dll", Path.Combine(StovePath, "dll/x64/BaseSDK.dll"));
		}
	}
}

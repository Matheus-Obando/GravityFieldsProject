using UnrealBuildTool;

public class GravityFields : ModuleRules
{
	public GravityFields(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			// Base class of UGFGravitySettings, the plugin's page in Project Settings.
			"DeveloperSettings",
			"Engine"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// Input bindings of AGFThirdPersonCharacter.
			"EnhancedInput",
			// XR head tracking in AGFPlayerController::UpdateRotation, matching APlayerController.
			"HeadMountedDisplay"
		});
	}
}

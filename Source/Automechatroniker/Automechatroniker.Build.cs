// Grand Theft Automechatroniker

using UnrealBuildTool;

public class Automechatroniker : ModuleRules
{
	public Automechatroniker(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// So that files in subfolders such as Map can include the ones up here
		PrivateIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"PhysicsCore",
			"ImageCore",
			"RenderCore",
			"RHI",
			"ProceduralMeshComponent"
		});

		// The car radio plays the songs from the PC
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"MediaAssets",
			"AudioMixer"
		});
	}
}

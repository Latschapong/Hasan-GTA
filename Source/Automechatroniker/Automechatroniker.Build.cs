// Grand Theft Automechatroniker

using UnrealBuildTool;

public class Automechatroniker : ModuleRules
{
	public Automechatroniker(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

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

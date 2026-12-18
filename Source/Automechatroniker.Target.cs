// Grand Theft Automechatroniker

using UnrealBuildTool;
using System.Collections.Generic;

public class AutomechatronikerTarget : TargetRules
{
	public AutomechatronikerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Automechatroniker");
	}
}

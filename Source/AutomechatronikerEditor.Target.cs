// Grand Theft Automechatroniker

using UnrealBuildTool;
using System.Collections.Generic;

public class AutomechatronikerEditorTarget : TargetRules
{
	public AutomechatronikerEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("Automechatroniker");
	}
}

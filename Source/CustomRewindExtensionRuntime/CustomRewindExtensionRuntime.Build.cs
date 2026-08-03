//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

using UnrealBuildTool;

public class CustomRewindExtensionRuntime : ModuleRules
{
	public CustomRewindExtensionRuntime(ReadOnlyTargetRules Target) : base(Target)
	{
        //PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;   
        PCHUsage = ModuleRules.PCHUsageMode.NoPCHs; bUseUnity = false;

        PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			// Public: the tracing macros expand into calling modules, which reference the channel directly.
			"TraceLog",
		});
	}
}

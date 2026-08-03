//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

using UnrealBuildTool;

public class CustomRewindExtensionEditor : ModuleRules
{
	public CustomRewindExtensionEditor(ReadOnlyTargetRules Target) : base(Target)
	{
        //PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;   
        PCHUsage = ModuleRules.PCHUsageMode.NoPCHs; bUseUnity = false;

        PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"CustomRewindExtensionRuntime",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// Clipboard copy out of the property view.
			"ApplicationCore",
			"GameplayInsights",
			"InputCore",
			"RewindDebugger",
			"RewindDebuggerInterface",
			"RewindDebuggerRuntimeInterface",
			"Slate",
			"SlateCore",
			"TraceAnalysis",
			"TraceLog",
			"TraceServices",
			"UnrealEd",
		});
	}
}

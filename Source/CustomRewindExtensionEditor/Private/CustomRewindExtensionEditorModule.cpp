//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomRewindExtensionEditorModule.h"

#include "Modules/ModuleManager.h"

#if CUSTOM_REWIND_TRACE_ENABLED
#include "CustomRewindExtension.h"
#include "CustomRewindTrack.h"
#include "CustomTraceModule.h"
#include "Features/IModularFeatures.h"
#include "IRewindDebuggerTrackCreator.h"
#include "RewindDebuggerRuntimeInterface/IRewindDebuggerRuntimeExtension.h"
#include "TraceServices/ModuleService.h"
#endif // CUSTOM_REWIND_TRACE_ENABLED

void FCustomRewindExtensionEditorModule::StartupModule()  { RegisterFeatures(); }
void FCustomRewindExtensionEditorModule::ShutdownModule() { UnregisterFeatures(); }

void FCustomRewindExtensionEditorModule::RegisterFeatures()
{
#if CUSTOM_REWIND_TRACE_ENABLED
	using namespace UE::CustomRewindExtension;

	TraceModule = MakeShared<FCustomTraceModule>();
	Extension = MakeShared<FCustomRewindExtension>();
	TrackCreator = MakeShared<FCustomRewindTrackCreator>();

	IModularFeatures& ModularFeatures = IModularFeatures::Get();
	ModularFeatures.RegisterModularFeature(TraceServices::ModuleFeatureName, TraceModule.Get());
	ModularFeatures.RegisterModularFeature(IRewindDebuggerRuntimeExtension::ModularFeatureName, Extension.Get());
	ModularFeatures.RegisterModularFeature(RewindDebugger::IRewindDebuggerTrackCreator::ModularFeatureName, TrackCreator.Get());
#endif // CUSTOM_REWIND_TRACE_ENABLED
}

void FCustomRewindExtensionEditorModule::UnregisterFeatures()
{
#if CUSTOM_REWIND_TRACE_ENABLED
	IModularFeatures& ModularFeatures = IModularFeatures::Get();
	ModularFeatures.UnregisterModularFeature(TraceServices::ModuleFeatureName, TraceModule.Get());
	ModularFeatures.UnregisterModularFeature(IRewindDebuggerRuntimeExtension::ModularFeatureName, Extension.Get());
	ModularFeatures.UnregisterModularFeature(RewindDebugger::IRewindDebuggerTrackCreator::ModularFeatureName, TrackCreator.Get());

	TrackCreator.Reset();
	Extension.Reset();
	TraceModule.Reset();
#endif // CUSTOM_REWIND_TRACE_ENABLED
}

IMPLEMENT_MODULE(FCustomRewindExtensionEditorModule, CustomRewindExtensionEditor);

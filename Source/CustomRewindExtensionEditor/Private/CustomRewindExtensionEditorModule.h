//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CustomRewindExtensionTrace.h"
#include "Modules/ModuleInterface.h"

#if CUSTOM_REWIND_TRACE_ENABLED
namespace UE::CustomRewindExtension
{
	class FCustomTraceModule;
	class FCustomRewindExtension;
	class FCustomRewindTrackCreator;
} // namespace UE::CustomRewindExtension
#endif // CUSTOM_REWIND_TRACE_ENABLED

class FCustomRewindExtensionEditorModule : public IModuleInterface
{
public:
	//~ Begin IModuleInterface
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	//~ End IModuleInterface

private:
	void RegisterFeatures();
	void UnregisterFeatures();

#if CUSTOM_REWIND_TRACE_ENABLED
	TSharedPtr<UE::CustomRewindExtension::FCustomTraceModule> TraceModule;
	TSharedPtr<UE::CustomRewindExtension::FCustomRewindExtension> Extension;
	TSharedPtr<UE::CustomRewindExtension::FCustomRewindTrackCreator> TrackCreator;
#endif // CUSTOM_REWIND_TRACE_ENABLED
};

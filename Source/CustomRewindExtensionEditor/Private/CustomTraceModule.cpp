//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomTraceModule.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "CustomTraceAnalyzer.h"
#include "CustomTraceProvider.h"
#include "CustomRewindExtensionTrace.h"

namespace UE::CustomRewindExtension
{

	FName FCustomTraceModule::ModuleName("CustomRewindDebugger");

	void FCustomTraceModule::GetModuleInfo(TraceServices::FModuleInfo& OutModuleInfo)
	{
		OutModuleInfo.Name = ModuleName;
		OutModuleInfo.DisplayName = TEXT("Custom Rewind Debugger");
	}

	void FCustomTraceModule::OnAnalysisBegin(TraceServices::IAnalysisSession& InSession)
	{
		TSharedPtr<FCustomTraceProvider> Provider = MakeShared<FCustomTraceProvider>(InSession);
		InSession.AddProvider(FCustomTraceProvider::ProviderName, Provider);
		InSession.AddAnalyzer(new FCustomTraceAnalyzer(InSession, *Provider));
	}

	void FCustomTraceModule::GetLoggers(TArray<const TCHAR*>& OutLoggers)
	{
		OutLoggers.Add(FCustomRewindTrace::LoggerName);
	}

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

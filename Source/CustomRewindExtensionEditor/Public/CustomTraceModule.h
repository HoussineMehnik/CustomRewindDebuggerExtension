//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CoreMinimal.h"
#include "CustomRewindExtensionTrace.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "TraceServices/ModuleService.h"

namespace UE::CustomRewindExtension
{

	class FCustomTraceModule : public TraceServices::IModule
	{
	public:
		//~ Begin TraceServices::IModule
		virtual void GetModuleInfo(TraceServices::FModuleInfo& OutModuleInfo) override;
		virtual void OnAnalysisBegin(TraceServices::IAnalysisSession& Session) override;
		virtual void GetLoggers(TArray<const TCHAR*>& OutLoggers) override;
		virtual void GenerateReports(const TraceServices::IAnalysisSession& Session, const TCHAR* CmdLine, const TCHAR* OutputDirectory) override {}
		virtual const TCHAR* GetCommandLineArgument() override { return TEXT("customrewinddebugger"); }
		//~ End TraceServices::IModule

	private:
		static FName ModuleName;
	};

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

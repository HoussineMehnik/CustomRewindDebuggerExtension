//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CoreTypes.h"
#include "CustomRewindExtensionTrace.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "Containers/Map.h"
#include "Trace/Analyzer.h"

namespace TraceServices
{
	class IAnalysisSession;
}

namespace UE::CustomRewindExtension
{
	class FCustomTraceProvider;
	struct FCustomRewindPropValue;
}

namespace UE::CustomRewindExtension
{

	class FCustomTraceAnalyzer : public UE::Trace::IAnalyzer
	{
	public:
		FCustomTraceAnalyzer(TraceServices::IAnalysisSession& InSession, FCustomTraceProvider& InProvider);

		//~ Begin IAnalyzer
		virtual void OnAnalysisBegin(const FOnAnalysisContext& Context) override;
		virtual bool OnEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context) override;
		//~ End IAnalyzer

	private:
		enum class ERouteId : uint16
		{
			StringId = 0,
			BarBegin = 1,
			BarEnd = 2,
			EventMark = 3,
		};

		/** Resolves an interned string id; id 0 means "no string". */
		FString LookupString(uint32 Id) const;

		/** Resolves a uint32 field holding an interned string id. */
		FString LookupStringField(const FOnEventContext& Context, const ANSICHAR* FieldName) const;

		/** Unpacks the parallel property arrays carried by a bar or event. */
		void ReadProps(const FOnEventContext& Context, TArray<FCustomRewindPropValue>& OutProps) const;

		TraceServices::IAnalysisSession& Session;
		FCustomTraceProvider& Provider;
		TMap<uint32, FString> Strings;
	};

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

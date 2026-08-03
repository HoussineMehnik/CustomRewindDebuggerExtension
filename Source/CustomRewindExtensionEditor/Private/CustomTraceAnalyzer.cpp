//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomTraceAnalyzer.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "CustomTraceProvider.h"
#include "TraceServices/Model/AnalysisSession.h"

namespace UE::CustomRewindExtension
{

	namespace
	{
		/** Must match the logger the runtime traces under; see FCustomRewindTrace::LoggerName. */
		constexpr const ANSICHAR* TraceLoggerName = "CustomRewindDebugger";
	}

	FCustomTraceAnalyzer::FCustomTraceAnalyzer(
		TraceServices::IAnalysisSession& InSession, FCustomTraceProvider& InProvider)
		: Session(InSession)
		, Provider(InProvider)
	{
	}

	void FCustomTraceAnalyzer::OnAnalysisBegin(const FOnAnalysisContext& Context)
	{
		FInterfaceBuilder& Builder = Context.InterfaceBuilder;
		Builder.RouteEvent(static_cast<uint16>(ERouteId::StringId), TraceLoggerName, "StringId");
		Builder.RouteEvent(static_cast<uint16>(ERouteId::BarBegin), TraceLoggerName, "BarBegin");
		Builder.RouteEvent(static_cast<uint16>(ERouteId::BarEnd), TraceLoggerName, "BarEnd");
		Builder.RouteEvent(static_cast<uint16>(ERouteId::EventMark), TraceLoggerName, "EventMark");
	}

	FString FCustomTraceAnalyzer::LookupString(uint32 Id) const
	{
		if (Id == 0)
		{
			return FString();
		}

		const FString* Found = Strings.Find(Id);
		return Found ? *Found : FString();
	}

	FString FCustomTraceAnalyzer::LookupStringField(const FOnEventContext& Context, const ANSICHAR* FieldName) const
	{
		return LookupString(Context.EventData.GetValue<uint32>(FieldName));
	}

	void FCustomTraceAnalyzer::ReadProps(const FOnEventContext& Context, TArray<FCustomRewindPropValue>& OutProps) const
	{
		const TArrayView<const uint32> NameIds = Context.EventData.GetArrayView<uint32>("PropNameIds");
		const TArrayView<const uint32> TypeNameIds = Context.EventData.GetArrayView<uint32>("PropTypeNameIds");
		const TArrayView<const uint32> ValueIds = Context.EventData.GetArrayView<uint32>("PropValueIds");
		const TArrayView<const uint32> AssetPathIds = Context.EventData.GetArrayView<uint32>("PropAssetPathIds");
		const TArrayView<const double> Numerics = Context.EventData.GetArrayView<double>("PropNumerics");
		const TArrayView<const int32> Parents = Context.EventData.GetArrayView<int32>("PropParents");
		const TArrayView<const uint8> Types = Context.EventData.GetArrayView<uint8>("PropTypes");

		// PropNameIds is the authority on row count; the rest are read defensively so a
		// truncated or future-shaped event degrades instead of reading out of bounds.
		const int32 Count = NameIds.Num();
		OutProps.Reserve(OutProps.Num() + Count);

		for (int32 Index = 0; Index < Count; ++Index)
		{
			FCustomRewindPropValue& Prop = OutProps.AddDefaulted_GetRef();
			Prop.Name = LookupString(NameIds[Index]);

			if (TypeNameIds.IsValidIndex(Index))
			{
				Prop.TypeName = LookupString(TypeNameIds[Index]);
			}
			if (ValueIds.IsValidIndex(Index))
			{
				Prop.Value = LookupString(ValueIds[Index]);
			}
			if (AssetPathIds.IsValidIndex(Index))
			{
				Prop.AssetPath = LookupString(AssetPathIds[Index]);
			}
			if (Numerics.IsValidIndex(Index))
			{
				Prop.Numeric = Numerics[Index];
			}
			if (Parents.IsValidIndex(Index))
			{
				Prop.ParentIndex = Parents[Index];
			}
			if (Types.IsValidIndex(Index))
			{
				Prop.Type = static_cast<ECustomRewindPropType>(Types[Index]);
			}
		}
	}

	bool FCustomTraceAnalyzer::OnEvent(uint16 RouteId, EStyle Style, const FOnEventContext& Context)
	{
		TraceServices::FAnalysisSessionEditScope EditScope(Session);

		switch (static_cast<ERouteId>(RouteId))
		{
		case ERouteId::StringId:
		{
			const uint32 Id = Context.EventData.GetValue<uint32>("Id");
			FString Value;
			Context.EventData.GetString("Value", Value);
			Strings.Add(Id, MoveTemp(Value));
			break;
		}
		case ERouteId::BarBegin:
		{
			const double WorldTime = Context.EventData.GetValue<double>("WorldTime");
			const uint64 ObjectId = Context.EventData.GetValue<uint64>("ObjectId");
			const FString Path = LookupStringField(Context, "PathId");

			TArray<FCustomRewindPropValue> Props;
			ReadProps(Context, Props);

			// AsSeconds() without the cycle returns 0 - trace events have no implicit timestamp.
			Provider.AppendBarBegin(WorldTime, Context.EventTime.AsSeconds(Context.EventData.GetValue<uint64>("Cycle")), ObjectId, Path, Props);
			Provider.RegisterTrackMetadata(Path, LookupStringField(Context, "AssetPathId"), LookupStringField(Context, "ClassNameId"),
				Context.EventData.GetValue<bool>("bIsBlueprint"));
			break;
		}
		case ERouteId::BarEnd:
		{
			const double WorldTime = Context.EventData.GetValue<double>("WorldTime");
			const uint64 ObjectId = Context.EventData.GetValue<uint64>("ObjectId");
			Provider.AppendBarEnd(WorldTime, ObjectId, LookupStringField(Context, "PathId"));
			break;
		}
		case ERouteId::EventMark:
		{
			const double WorldTime = Context.EventData.GetValue<double>("WorldTime");
			const uint64 ObjectId = Context.EventData.GetValue<uint64>("ObjectId");
			const FString Path = LookupStringField(Context, "PathId");

			TArray<FCustomRewindPropValue> Props;
			ReadProps(Context, Props);

			Provider.AppendEvent(WorldTime, Context.EventTime.AsSeconds(Context.EventData.GetValue<uint64>("Cycle")), ObjectId, Path, Props);
			Provider.RegisterTrackMetadata(Path, LookupStringField(Context, "AssetPathId"), LookupStringField(Context, "ClassNameId"),
				Context.EventData.GetValue<bool>("bIsBlueprint"));
			break;
		}
		default:
			break;
		}

		return true;
	}

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

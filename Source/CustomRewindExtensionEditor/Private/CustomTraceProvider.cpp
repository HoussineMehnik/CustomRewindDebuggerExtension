//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomTraceProvider.h"

#if CUSTOM_REWIND_TRACE_ENABLED

namespace UE::CustomRewindExtension
{

	FName FCustomTraceProvider::ProviderName("CustomRewindTraceProvider");

	FCustomTraceProvider::FCustomTraceProvider(TraceServices::IAnalysisSession& InSession) : Session(InSession) {}

	// ---------------------------------------------------------------------------
	// Write
	// ---------------------------------------------------------------------------

	void FCustomTraceProvider::RegisterPath(FObjectData& Data, const FString& Path)
	{
		FString Current = Path;

		// Walk up to the root, stopping as soon as we hit a path we've already linked.
		while (!Current.IsEmpty())
		{
			if (Data.KnownPaths.Contains(Current))
			{
				break;
			}

			Data.KnownPaths.Add(Current);

			FString Parent;
			int32 SlashIndex = INDEX_NONE;
			if (Current.FindLastChar(TEXT('/'), SlashIndex))
			{
				Parent = Current.Left(SlashIndex);
			}

			Data.ChildPaths.FindOrAdd(Parent).AddUnique(Current);

			Current = Parent;
		}
	}

	void FCustomTraceProvider::AppendProps(FObjectData& Data, TArrayView<const FCustomRewindPropValue> Props, int32& OutStart, int32& OutEnd)
	{
		OutStart = Data.Props.Num();
		Data.Props.Append(Props.GetData(), Props.Num());
		OutEnd = Data.Props.Num();
	}

	void FCustomTraceProvider::AppendBarBegin(double WorldTime, double ProfileTime, uint64 ObjectId, const FString& Path, TArrayView<const FCustomRewindPropValue> Props)
	{
		Session.WriteAccessCheck();
		LatestRecordTime = FMath::Max(LatestRecordTime, WorldTime);

		FObjectData& Data = ObjectDataMap.FindOrAdd(ObjectId);
		RegisterPath(Data, Path);

		FCustomBarRecord& Record = Data.Bars.AddDefaulted_GetRef();
		Record.Path = Path;
		Record.StartTime = WorldTime;
		Record.ProfileTime = ProfileTime;
		AppendProps(Data, Props, Record.PropStart, Record.PropEnd);
	}

	void FCustomTraceProvider::AppendBarEnd(double WorldTime, uint64 ObjectId, const FString& Path)
	{
		Session.WriteAccessCheck();
		LatestRecordTime = FMath::Max(LatestRecordTime, WorldTime);

		FObjectData* Data = ObjectDataMap.Find(ObjectId);
		if (!Data)
		{
			return;
		}

		// Close the most recent still-open bar on this path, so nested opens unwind in order.
		for (int32 Index = Data->Bars.Num() - 1; Index >= 0; --Index)
		{
			FCustomBarRecord& Record = Data->Bars[Index];
			if (Record.EndTime < 0.0 && Record.Path == Path)
			{
				Record.EndTime = WorldTime;
				return;
			}
		}
	}

	void FCustomTraceProvider::AppendEvent(double WorldTime, double ProfileTime, uint64 ObjectId, const FString& Path, TArrayView<const FCustomRewindPropValue> Props)
	{
		Session.WriteAccessCheck();
		LatestRecordTime = FMath::Max(LatestRecordTime, WorldTime);

		FObjectData& Data = ObjectDataMap.FindOrAdd(ObjectId);
		RegisterPath(Data, Path);

		FCustomEventRecord& Record = Data.Events.AddDefaulted_GetRef();
		Record.Path = Path;
		Record.EventTime = WorldTime;
		Record.ProfileTime = ProfileTime;
		AppendProps(Data, Props, Record.PropStart, Record.PropEnd);
	}

	void FCustomTraceProvider::RegisterTrackMetadata(const FString& Path, const FString& AssetPath, const FString& ClassName, bool bIsBlueprint)
	{
		Session.WriteAccessCheck();

		// First non-empty value wins: only records made from an object carry any of this.
		FTrackMetadata& Metadata = MetadataByPath.FindOrAdd(Path);

		if (!AssetPath.IsEmpty() && Metadata.AssetPath.IsEmpty())
		{
			Metadata.AssetPath = AssetPath;
		}
		if (!ClassName.IsEmpty() && Metadata.ClassName.IsEmpty())
		{
			Metadata.ClassName = ClassName;
			Metadata.bIsBlueprint = bIsBlueprint;
		}
	}

	// ---------------------------------------------------------------------------
	// Read
	// ---------------------------------------------------------------------------

	bool FCustomTraceProvider::HasData(uint64 ObjectId) const
	{
		const FObjectData* Data = ObjectDataMap.Find(ObjectId);
		return Data != nullptr && (!Data->Bars.IsEmpty() || !Data->Events.IsEmpty());
	}

	void FCustomTraceProvider::EnumerateObjectIds(TFunctionRef<void(uint64)> Callback) const
	{
		for (const TPair<uint64, FObjectData>& Pair : ObjectDataMap)
		{
			if (!Pair.Value.Bars.IsEmpty() || !Pair.Value.Events.IsEmpty())
			{
				Callback(Pair.Key);
			}
		}
	}

	void FCustomTraceProvider::EnumerateBars(uint64 ObjectId, TFunctionRef<bool(const FCustomBarRecord&)> Callback) const
	{
		if (const FObjectData* Data = ObjectDataMap.Find(ObjectId))
		{
			for (const FCustomBarRecord& Record : Data->Bars)
			{
				if (!Callback(Record))
				{
					break;
				}
			}
		}
	}

	void FCustomTraceProvider::EnumerateEvents(uint64 ObjectId, TFunctionRef<bool(const FCustomEventRecord&)> Callback) const
	{
		if (const FObjectData* Data = ObjectDataMap.Find(ObjectId))
		{
			for (const FCustomEventRecord& Record : Data->Events)
			{
				if (!Callback(Record))
				{
					break;
				}
			}
		}
	}

	TArrayView<const FCustomRewindPropValue> FCustomTraceProvider::GetProps(uint64 ObjectId, int32 PropStart, int32 PropEnd) const
	{
		const FObjectData* Data = ObjectDataMap.Find(ObjectId);
		if (!Data || PropStart < 0 || PropEnd > Data->Props.Num() || PropStart >= PropEnd)
		{
			return TArrayView<const FCustomRewindPropValue>();
		}

		return TArrayView<const FCustomRewindPropValue>(Data->Props.GetData() + PropStart, PropEnd - PropStart);
	}

	void FCustomTraceProvider::EnumerateRecordsAtTime(uint64 ObjectId, const FString& Path, double ScrubTime,
		const TRange<double>& CursorFrame, TFunctionRef<void(int32, int32)> Callback) const
	{
		const FObjectData* Data = ObjectDataMap.Find(ObjectId);
		if (!Data)
		{
			return;
		}

		const bool bHasFrame = !CursorFrame.IsEmpty();

		// An instant record is current for the rest of the frame that made it: it belongs to the
		// cursor's frame, and the cursor has reached it. The first test stops it surviving into
		// the next frame, the second stops it reporting before the cursor gets there. Frames are
		// in the profile clock, timestamps in the scrub clock, so each test uses its own.
		auto IsInstantCurrent = [&](double RecordProfileTime, double RecordScrubTime)
			{
				return bHasFrame
					&& RecordProfileTime > 0.0
					&& CursorFrame.Contains(RecordProfileTime)
					&& RecordScrubTime <= ScrubTime;
			};

		auto IsBarCurrent = [&](const FCustomBarRecord& Record)
			{
				const bool bStillOpen = Record.EndTime < 0.0;
				if (Record.StartTime <= ScrubTime && (bStillOpen || Record.EndTime >= ScrubTime))
				{
					return true;
				}

				// A bar that opens and closes within one frame is thinner than the cursor can
				// land on, so it reads like an instant record instead.
				return IsInstantCurrent(Record.ProfileTime, Record.StartTime);
			};

		struct FCurrentRecord
		{
			double Time = 0.0;
			int32 PropStart = 0;
			int32 PropEnd = 0;
		};

		TArray<FCurrentRecord, TInlineAllocator<8>> CurrentRecords;

		for (const FCustomBarRecord& Record : Data->Bars)
		{
			if (Record.Path == Path && IsBarCurrent(Record))
			{
				CurrentRecords.Add({ Record.StartTime, Record.PropStart, Record.PropEnd });
			}
		}

		// Without a frame length there is no span to test against, so the most recent dot stands
		// in - but only when no bar already describes the moment.
		double NewestEventTime = -TNumericLimits<double>::Max();
		const bool bUseNewestEvent = !bHasFrame && CurrentRecords.IsEmpty();

		if (bUseNewestEvent)
		{
			for (const FCustomEventRecord& Record : Data->Events)
			{
				if (Record.Path == Path && Record.EventTime <= ScrubTime)
				{
					NewestEventTime = FMath::Max(NewestEventTime, Record.EventTime);
				}
			}
		}

		for (const FCustomEventRecord& Record : Data->Events)
		{
			if (Record.Path != Path)
			{
				continue;
			}

			const bool bCurrent = bHasFrame
				? IsInstantCurrent(Record.ProfileTime, Record.EventTime)
				: (bUseNewestEvent && Record.EventTime == NewestEventTime);

			if (bCurrent)
			{
				CurrentRecords.Add({ Record.EventTime, Record.PropStart, Record.PropEnd });
			}
		}

		// Stable: records sharing a timestamp keep the order they were recorded in.
		CurrentRecords.StableSort([](const FCurrentRecord& A, const FCurrentRecord& B)
			{
				return A.Time < B.Time;
			});

		for (const FCurrentRecord& Record : CurrentRecords)
		{
			Callback(Record.PropStart, Record.PropEnd);
		}
	}

	void FCustomTraceProvider::EnumerateChildPaths(uint64 ObjectId, const FString& ParentPath, TFunctionRef<bool(const FString&)> Callback) const
	{
		const FObjectData* Data = ObjectDataMap.Find(ObjectId);
		if (!Data)
		{
			return;
		}

		if (const TArray<FString>* Children = Data->ChildPaths.Find(ParentPath))
		{
			for (const FString& Child : *Children)
			{
				if (!Callback(Child))
				{
					break;
				}
			}
		}
	}

	FString FCustomTraceProvider::GetAssetPath(const FString& Path) const
	{
		const FTrackMetadata* Metadata = MetadataByPath.Find(Path);
		return Metadata ? Metadata->AssetPath : FString();
	}

	FString FCustomTraceProvider::GetClassName(const FString& Path) const
	{
		const FTrackMetadata* Metadata = MetadataByPath.Find(Path);
		return Metadata ? Metadata->ClassName : FString();
	}

	bool FCustomTraceProvider::IsBlueprintTrack(const FString& Path) const
	{
		const FTrackMetadata* Metadata = MetadataByPath.Find(Path);
		return Metadata && Metadata->bIsBlueprint;
	}

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

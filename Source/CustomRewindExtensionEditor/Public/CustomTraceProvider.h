//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CoreMinimal.h"
#include "CustomRewindExtensionTrace.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "TraceServices/Model/AnalysisSession.h"

namespace UE::CustomRewindExtension
{

	/** One recorded property row. Mirrors FCustomRewindProp with its strings already resolved. */
	struct FCustomRewindPropValue
	{
		FString Name;
		FString TypeName;
		FString Value;	// display text for String rows, display name for Object rows
		FString AssetPath;	// asset path for Object rows
		double Numeric = 0.0;
		int32 ParentIndex = INDEX_NONE;
		ECustomRewindPropType Type = ECustomRewindPropType::String;
	};

	/**
	 * A duration bar on one track. Its properties live in the owning object's shared storage.
	 *
	 * Times are kept in two clocks on purpose. StartTime/EndTime are world elapsed seconds,
	 * which is what the timeline and the scrub cursor speak. ProfileTime is seconds since the
	 * trace began, which is the clock TraceServices frames use; without it there's no way to
	 * ask which frame a record belongs to.
	 */
	struct FCustomBarRecord
	{
		FString Path;
		double StartTime = 0.0;
		double EndTime = -1.0;
		double ProfileTime = 0.0;
		int32 PropStart = 0;
		int32 PropEnd = 0;
	};

	/** A point event on one track. */
	struct FCustomEventRecord
	{
		FString Path;
		double EventTime = 0.0;
		double ProfileTime = 0.0;
		int32 PropStart = 0;
		int32 PropEnd = 0;
	};

	class FCustomTraceProvider : public TraceServices::IProvider
	{
	public:

		static FName ProviderName;

		explicit FCustomTraceProvider(TraceServices::IAnalysisSession& InSession);

		// ---- Write ----
		void AppendBarBegin(double WorldTime, double ProfileTime, uint64 ObjectId, const FString& Path, TArrayView<const FCustomRewindPropValue> Props);
		void AppendBarEnd(double WorldTime, uint64 ObjectId, const FString& Path);
		void AppendEvent(double WorldTime, double ProfileTime, uint64 ObjectId, const FString& Path, TArrayView<const FCustomRewindPropValue> Props);
		void RegisterTrackMetadata(const FString& Path, const FString& AssetPath, const FString& ClassName, bool bIsBlueprint);

		// ---- Read ----
		bool HasData(uint64 ObjectId) const;

		/** Every object that recorded at least one bar or event. */
		void EnumerateObjectIds(TFunctionRef<void(uint64)> Callback) const;

		void EnumerateBars(uint64 ObjectId, TFunctionRef<bool(const FCustomBarRecord&)> Callback) const;
		void EnumerateEvents(uint64 ObjectId, TFunctionRef<bool(const FCustomEventRecord&)> Callback) const;

		/** Resolves a record's [PropStart, PropEnd) span against the object's shared property storage. */
		TArrayView<const FCustomRewindPropValue> GetProps(uint64 ObjectId, int32 PropStart, int32 PropEnd) const;

		/**
		 * Property spans of every record on Path current at ScrubTime, oldest first. Bars and
		 * events come back together, since one track carries both.
		 *
		 * A bar is current while it spans ScrubTime, in world elapsed seconds. An instant record -
		 * an event, or a bar too short to span the cursor - is current for the rest of the frame
		 * that made it: it has to belong to CursorFrame, and the cursor has to have reached it.
		 *
		 * CursorFrame is the frame the cursor sits in, in the trace profile clock. Pass an empty
		 * range when no frame is available: events then fall back to the most recent at or before
		 * the cursor, and only if no bar is current.
		 */
		void EnumerateRecordsAtTime(uint64 ObjectId, const FString& Path, double ScrubTime,
			const TRange<double>& CursorFrame,
			TFunctionRef<void(int32 PropStart, int32 PropEnd)> Callback) const;

		/**
		 * Immediate child paths of ParentPath for this object; pass an empty ParentPath for top-level groups.
		 * Paths are full, not relative - "Combat" yields "Combat/Fireball".
		 */
		void EnumerateChildPaths(uint64 ObjectId, const FString& ParentPath, TFunctionRef<bool(const FString&)> Callback) const;

		FString GetAssetPath(const FString& Path) const;
		FString GetClassName(const FString& Path) const;
		bool IsBlueprintTrack(const FString& Path) const;

		/** World elapsed time of the last record of any kind, which is how far the data reaches. */
		double GetLatestRecordTime() const { return LatestRecordTime; }

	private:

		struct FObjectData
		{
			TArray<FCustomBarRecord> Bars;
			TArray<FCustomEventRecord> Events;
			TArray<FCustomRewindPropValue> Props;

			/** Every path seen for this object, plus parent -> immediate children, built as records arrive. */
			TSet<FString> KnownPaths;
			TMap<FString, TArray<FString>> ChildPaths;
		};

		/** Adds Path and any of its ancestors that aren't registered yet. */
		static void RegisterPath(FObjectData& Data, const FString& Path);

		/** Copies Props into the object's shared storage and returns the span they landed in. */
		static void AppendProps(FObjectData& Data, TArrayView<const FCustomRewindPropValue> Props, int32& OutStart, int32& OutEnd);

		/** Track appearance, recorded once per path rather than per record. */
		struct FTrackMetadata
		{
			FString AssetPath;
			FString ClassName;
			bool bIsBlueprint = false;
		};

		TraceServices::IAnalysisSession& Session;
		TMap<uint64, FObjectData> ObjectDataMap;
		TMap<FString, FTrackMetadata> MetadataByPath;
		double LatestRecordTime = 0.0;
	};

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CoreMinimal.h"
#include "CustomRewindExtensionTrace.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "IRewindDebuggerTrackCreator.h"
#include "RewindDebuggerTrack.h"
#include "SEventTimelineView.h"

namespace UE::CustomRewindExtension
{

	/**
	 * One node of a track path. Renders whatever bars and events were recorded at its own path,
	 * and hosts a child track per deeper path. Depth is not fixed: "Combat" holds "Combat/Fireball"
	 * holds "Combat/Fireball/Impact", all with the same class.
	 */
	class FCustomRewindPathTrack : public RewindDebugger::FRewindDebuggerTrack
	{
	public:
		FCustomRewindPathTrack(uint64 InActorId, const FString& InPath);

		const FString& GetPath() const { return Path; }

	protected:
		//~ Begin FRewindDebuggerTrack
		virtual FSlateIcon GetIconInternal() override;
		virtual FText GetDisplayNameInternal() const override;
		virtual FName GetNameInternal() const override;
		virtual bool UpdateInternal() override;
		virtual TSharedPtr<SWidget> GetTimelineViewInternal() override;
		virtual TSharedPtr<SWidget> GetDetailsViewInternal() override;
		virtual bool HandleDoubleClickInternal() override;
		virtual TConstArrayView<TSharedPtr<RewindDebugger::FRewindDebuggerTrack>> GetChildrenInternal(TArray<TSharedPtr<RewindDebugger::FRewindDebuggerTrack>>& OutTracks) const override;
		//~ End FRewindDebuggerTrack

	private:
		TSharedPtr<SEventTimelineView::FTimelineEventData> GetEventData() const;

		uint64 ActorId = 0;
		FString Path;
		FString DisplayName;
		FName TrackFName;

		mutable TSharedPtr<SEventTimelineView::FTimelineEventData> EventData;
		mutable int32 EventUpdateRequested = 0;

		class SPathDetailsPanel;
		TSharedPtr<SPathDetailsPanel> DetailsPanel;
		TArray<TSharedPtr<FCustomRewindPathTrack>> Children;
	};

	/** Root track: one per actor, hosting its top-level path segments. */
	class FCustomRewindRootTrack : public RewindDebugger::FRewindDebuggerTrack
	{
	public:
		explicit FCustomRewindRootTrack(uint64 InActorId);

	protected:
		//~ Begin FRewindDebuggerTrack
		virtual FSlateIcon GetIconInternal() override;
		virtual FText GetDisplayNameInternal() const override;
		virtual FName GetNameInternal() const override;
		virtual bool UpdateInternal() override;
		virtual TConstArrayView<TSharedPtr<RewindDebugger::FRewindDebuggerTrack>> GetChildrenInternal(TArray<TSharedPtr<RewindDebugger::FRewindDebuggerTrack>>& OutTracks) const override;
		//~ End FRewindDebuggerTrack

	private:
		uint64 ActorId = 0;
		TArray<TSharedPtr<FCustomRewindPathTrack>> Children;
	};

	/** Track creator */
	class FCustomRewindTrackCreator : public RewindDebugger::IRewindDebuggerTrackCreator
	{
	protected:
		//~ Begin IRewindDebuggerTrackCreator
		virtual FName GetTargetTypeNameInternal() const override;
		virtual FName GetNameInternal() const override;
		virtual void GetTrackTypesInternal(TArray<RewindDebugger::FRewindDebuggerTrackType>& Types) const override;
		virtual TSharedPtr<RewindDebugger::FRewindDebuggerTrack> CreateTrackInternal(const RewindDebugger::FObjectId& InObjectId) const override;
		virtual bool HasDebugInfoInternal(const RewindDebugger::FObjectId& InObjectId) const override;
		//~ End IRewindDebuggerTrackCreator
	};

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

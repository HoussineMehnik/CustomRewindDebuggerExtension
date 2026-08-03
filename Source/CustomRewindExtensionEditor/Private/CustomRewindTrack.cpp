//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomRewindTrack.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "CustomTraceProvider.h"
#include "IRewindDebugger.h"
#include "SCustomRewindPropertyView.h"
#include "SEventTimelineView.h"
#include "SSimpleTimeSlider.h"
#include "Styling/AppStyle.h"
#include "TraceServices/Model/AnalysisSession.h"
#include "TraceServices/Model/Frames.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "CustomRewindTrack"

namespace UE::CustomRewindExtension
{

	// ======================================================================
	// Shared helpers
	// ======================================================================

	namespace
	{
		/** Last segment of a path - what the track shows as its name. */
		FString GetLeafSegment(const FString& InPath)
		{
			int32 SlashIndex = INDEX_NONE;
			if (InPath.FindLastChar(TEXT('/'), SlashIndex))
			{
				return InPath.Mid(SlashIndex + 1);
			}
			return InPath;
		}

		/** Alphabetical, case-insensitive. Siblings share a prefix, so this orders by leaf name. */
		void SortTracksByPath(TArray<TSharedPtr<FCustomRewindPathTrack>>& InOutTracks)
		{
			InOutTracks.Sort([](const TSharedPtr<FCustomRewindPathTrack>& A, const TSharedPtr<FCustomRewindPathTrack>& B)
				{
					return A->GetPath().Compare(B->GetPath(), ESearchCase::IgnoreCase) < 0;
				});
		}

		FLinearColor NameToColor(const FString& Name)
		{
			const uint32 Hash = GetTypeHash(Name);
			return FLinearColor::MakeFromHSV8(uint8(Hash & 0xFF), uint8(180 + ((Hash >> 8) & 0x4F)), 200);
		}

		const FCustomTraceProvider* GetProvider(const TraceServices::IAnalysisSession& InSession)
		{
			return InSession.ReadProvider<FCustomTraceProvider>(FCustomTraceProvider::ProviderName);
		}

		FSlateIcon GetTrackIcon(const FString& Path)
		{
			const IRewindDebugger* Debugger = IRewindDebugger::Instance();
			const TraceServices::IAnalysisSession* Session = Debugger ? Debugger->GetAnalysisSession() : nullptr;
			if (Session)
			{
				TraceServices::FAnalysisSessionReadScope ReadScope(*Session);
				if (const FCustomTraceProvider* Provider = GetProvider(*Session))
				{
					if (Provider->IsBlueprintTrack(Path))
					{
						return FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Blueprint");
					}

					const FString ClassName = Provider->GetClassName(Path);
					if (!ClassName.IsEmpty())
					{
						const FName IconName(*FString::Printf(TEXT("ClassIcon.%s"), *ClassName));
						const FSlateBrush* Brush = FAppStyle::Get().GetOptionalBrush(IconName);
						if (Brush && Brush != FAppStyle::GetNoBrush())
						{
							return FSlateIcon(FAppStyle::GetAppStyleSetName(), IconName);
						}
					}
				}
			}

			return FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Info");
		}

		/** Draws duration bars behind the event dots. */
		class SBarTimeline : public SLeafWidget
		{
		public:
			using FBarCollector = TFunction<void(
				const FCustomTraceProvider* Provider, const IRewindDebugger* Debugger,
				TArray<TPair<double, double>>& OutBars)>;

			SLATE_BEGIN_ARGS(SBarTimeline) {}
				SLATE_ATTRIBUTE(TRange<double>, ViewRange)
				SLATE_ARGUMENT(FString, ColorKey)
			SLATE_END_ARGS()

			void SetBarCollector(FBarCollector InCollector) { Collector = MoveTemp(InCollector); }

			void Construct(const FArguments& Args)
			{
				ViewRange = Args._ViewRange;
				ColorKey = Args._ColorKey;
				Brush = FAppStyle::GetBrush("Sequencer.SectionArea.Background");
			}

			FVector2D ComputeDesiredSize(float) const override
			{
				return { 100.f, 20.f };
			}

			void Tick(const FGeometry&, double, float) override
			{
				Invalidate(EInvalidateWidgetReason::Paint);
			}

			int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
				FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle&, bool) const override
			{
				const IRewindDebugger* Debugger = IRewindDebugger::Instance();
				if (!Debugger)
				{
					return LayerId;
				}

				const TraceServices::IAnalysisSession* Session = Debugger->GetAnalysisSession();
				if (!Session)
				{
					return LayerId;
				}

				TraceServices::FAnalysisSessionReadScope ReadScope(*Session);
				const FCustomTraceProvider* Provider = GetProvider(*Session);
				if (!Provider)
				{
					return LayerId;
				}

				const TRange<double> CurrentViewRange = ViewRange.Get();
				if (CurrentViewRange.IsEmpty())
				{
					return LayerId;
				}

				SSimpleTimeSlider::FScrubRangeToScreen RangeToScreen(CurrentViewRange, Geometry.GetLocalSize());
				const float SizeY = Geometry.Size.Y;

				TArray<TPair<double, double>> Bars;
				if (Collector)
				{
					Collector(Provider, Debugger, Bars);
				}

				if (Bars.IsEmpty())
				{
					return LayerId;
				}

				const FLinearColor BaseColor = NameToColor(ColorKey);
				for (const TPair<double, double>& Bar : Bars)
				{
					const double StartTime = Bar.Key;
					const double EndTime = Bar.Value;

					if (StartTime > CurrentViewRange.GetUpperBoundValue() || EndTime < CurrentViewRange.GetLowerBoundValue())
					{
						continue;
					}

					float X0 = RangeToScreen.InputToLocalX(StartTime);
					float X1 = RangeToScreen.InputToLocalX(EndTime);
					float Width = FMath::Max(X1 - X0, 2.f);

					FLinearColor FillColor = BaseColor;
					FillColor.A = 0.45f;
					FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
						Geometry.ToPaintGeometry({ Width, SizeY - 2.f }, FSlateLayoutTransform({ X0, 1.f })),
						Brush, ESlateDrawEffect::None, FillColor);

					FLinearColor BorderColor = BaseColor;
					BorderColor.A = 1.f;
					FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
						Geometry.ToPaintGeometry({ Width, 1.5f }, FSlateLayoutTransform({ X0, 1.f })),
						Brush, ESlateDrawEffect::None, BorderColor);
					FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
						Geometry.ToPaintGeometry({ Width, 1.5f }, FSlateLayoutTransform({ X0, SizeY - 3.5f })),
						Brush, ESlateDrawEffect::None, BorderColor);
				}
				return LayerId + 2;
			}

		private:
			TAttribute<TRange<double>> ViewRange;
			FString ColorKey;
			FBarCollector Collector;
			const FSlateBrush* Brush = nullptr;
		};

	} // namespace


	// ======================================================================
	// FCustomRewindPathTrack::SPathDetailsPanel
	// ======================================================================

	/**
	 * Feeds the property view everything recorded on this track at the scrub time - the bars
	 * covering it and the dots inside the frame it lands in - oldest first.
	 */
	class FCustomRewindPathTrack::SPathDetailsPanel : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SPathDetailsPanel) {}
			SLATE_ARGUMENT(uint64, ActorId)
			SLATE_ARGUMENT(FString, Path)
		SLATE_END_ARGS()

		void Construct(const FArguments& Args)
		{
			ActorId = Args._ActorId;
			Path = Args._Path;

			ChildSlot
			[
				SAssignNew(PropertyView, SCustomRewindPropertyView)
			];
		}

		void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override
		{
			SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);

			const IRewindDebugger* Debugger = IRewindDebugger::Instance();
			if (!Debugger)
			{
				return;
			}

			const double ScrubTime = Debugger->GetScrubTime();
			if (ScrubTime == CachedScrubTime)
			{
				return;
			}
			CachedScrubTime = ScrubTime;

			const TraceServices::IAnalysisSession* Session = Debugger->GetAnalysisSession();
			if (!Session)
			{
				return;
			}

			TArray<TSharedRef<FCustomRewindPropNode>> Nodes;
			{
				TraceServices::FAnalysisSessionReadScope ReadScope(*Session);
				const FCustomTraceProvider* Provider = GetProvider(*Session);
				if (!Provider)
				{
					return;
				}

				// The frame the cursor is in. Frames live in the profile clock, so this is driven
				// by CurrentTraceTime rather than the scrub time.
				TRange<double> CursorFrame = TRange<double>::Empty();
				{
					TraceServices::FFrame Frame;
					const TraceServices::IFrameProvider& FrameProvider = TraceServices::ReadFrameProvider(*Session);
					if (FrameProvider.GetFrameFromTime(TraceFrameType_Game, Debugger->CurrentTraceTime(), Frame))
					{
						CursorFrame = TRange<double>::Inclusive(Frame.StartTime, Frame.EndTime);
					}
				}

				TArray<TPair<int32, int32>> Spans;
				Provider->EnumerateRecordsAtTime(ActorId, Path, ScrubTime, CursorFrame,
					[&Spans](int32 PropStart, int32 PropEnd) { Spans.Emplace(PropStart, PropEnd); });

				if (Spans.Num() == 1)
				{
					Nodes = BuildPropNodes(Provider->GetProps(ActorId, Spans[0].Key, Spans[0].Value));
				}
				else
				{
					// Several records share this moment; each gets its own collapsible entry.
					for (int32 Index = 0; Index < Spans.Num(); ++Index)
					{
						const TArrayView<const FCustomRewindPropValue> Props =
							Provider->GetProps(ActorId, Spans[Index].Key, Spans[Index].Value);

						TSharedRef<FCustomRewindPropNode> Entry = MakeShared<FCustomRewindPropNode>();
						Entry->Name = FText::FromString(FString::Printf(TEXT("[%d]"), Index));
						Entry->Id = GetTypeHash(Index + 1);

						// Summarise with the first row so the collapsed entry still says something.
						if (!Props.IsEmpty())
						{
							Entry->Value = FormatCustomRewindPropValue(Props[0]);
						}

						for (const TSharedRef<FCustomRewindPropNode>& Child : BuildPropNodes(Props, Entry->Id))
						{
							Entry->AddChild(Child);
						}

						Nodes.Add(Entry);
					}
				}
			}

			PropertyView->SetNodes(MoveTemp(Nodes));
		}

	private:
		uint64 ActorId = 0;
		FString Path;
		double CachedScrubTime = -1.0;
		TSharedPtr<SCustomRewindPropertyView> PropertyView;
	};


	// ======================================================================
	// FCustomRewindPathTrack
	// ======================================================================

	FCustomRewindPathTrack::FCustomRewindPathTrack(uint64 InActorId, const FString& InPath)
		: ActorId(InActorId)
		, Path(InPath)
		, DisplayName(GetLeafSegment(InPath))
		, TrackFName(*InPath)
	{
		EventData = MakeShared<SEventTimelineView::FTimelineEventData>();

		SAssignNew(DetailsPanel, SPathDetailsPanel)
			.ActorId(ActorId)
			.Path(Path);
	}

	FSlateIcon FCustomRewindPathTrack::GetIconInternal()
	{
		return GetTrackIcon(Path);
	}

	FText FCustomRewindPathTrack::GetDisplayNameInternal() const
	{
		return FText::FromString(DisplayName);
	}

	FName FCustomRewindPathTrack::GetNameInternal() const
	{
		return TrackFName;
	}

	TSharedPtr<SEventTimelineView::FTimelineEventData> FCustomRewindPathTrack::GetEventData() const
	{
		if (!EventData.IsValid())
		{
			EventData = MakeShared<SEventTimelineView::FTimelineEventData>();
		}
		EventUpdateRequested++;
		return EventData;
	}

	TSharedPtr<SWidget> FCustomRewindPathTrack::GetTimelineViewInternal()
	{
		const uint64 LocalActorId = ActorId;
		const FString LocalPath = Path;

		TSharedRef<SBarTimeline> BarWidget = SNew(SBarTimeline)
			.ViewRange_Lambda([] { return IRewindDebugger::Instance()->GetCurrentViewRange(); })
			.ColorKey(Path);

		BarWidget->SetBarCollector([LocalActorId, LocalPath](
			const FCustomTraceProvider* Provider, const IRewindDebugger* Debugger, TArray<TPair<double, double>>& OutBars)
			{
				Provider->EnumerateBars(LocalActorId, [&](const FCustomBarRecord& Record) -> bool
					{
						if (Record.Path != LocalPath)
						{
							return true;
						}

						// An unclosed bar runs to the end of the recording, which is the data
						// extent - not the scrub time, or the bar would follow the cursor.
						const double EndTime = (Record.EndTime >= 0.0)
							? Record.EndTime
							: FMath::Max(Record.StartTime, FMath::Max(Provider->GetLatestRecordTime(), Debugger->GetRecordingDuration()));

						OutBars.Emplace(Record.StartTime, EndTime);
						return true;
					});
			});

		return SNew(SOverlay)
			+ SOverlay::Slot()[BarWidget]
			+ SOverlay::Slot()
			[
				SNew(SEventTimelineView)
				.ViewRange_Lambda([] { return IRewindDebugger::Instance()->GetCurrentViewRange(); })
				.EventData_Raw(this, &FCustomRewindPathTrack::GetEventData)
			];
	}

	TSharedPtr<SWidget> FCustomRewindPathTrack::GetDetailsViewInternal()
	{
		return DetailsPanel;
	}

	bool FCustomRewindPathTrack::HandleDoubleClickInternal()
	{
		const TraceServices::IAnalysisSession* Session = IRewindDebugger::Instance()->GetAnalysisSession();
		if (!Session)
		{
			return false;
		}

		FString AssetPath;
		{
			TraceServices::FAnalysisSessionReadScope ReadScope(*Session);
			const FCustomTraceProvider* Provider = GetProvider(*Session);
			if (!Provider)
			{
				return false;
			}
			AssetPath = Provider->GetAssetPath(Path);
		}

		if (AssetPath.IsEmpty())
		{
			return false;
		}

		OpenCustomRewindAsset(AssetPath);
		return true;
	}

	TConstArrayView<TSharedPtr<RewindDebugger::FRewindDebuggerTrack>>
		FCustomRewindPathTrack::GetChildrenInternal(TArray<TSharedPtr<RewindDebugger::FRewindDebuggerTrack>>& OutTracks) const
	{
		// Callers walk the returned view *and* OutTracks, so report children through one of
		// them only - returning a view of OutTracks would visit every child twice.
		OutTracks.Reserve(OutTracks.Num() + Children.Num());

		for (const TSharedPtr<FCustomRewindPathTrack>& Child : Children)
		{
			OutTracks.Add(Child);
		}

		return {};
	}

	bool FCustomRewindPathTrack::UpdateInternal()
	{
		IRewindDebugger* Debugger = IRewindDebugger::Instance();
		if (!Debugger)
		{
			return false;
		}

		const TraceServices::IAnalysisSession* Session = Debugger->GetAnalysisSession();
		if (!Session)
		{
			return false;
		}

		// Refresh event dots, throttled the same way the rest of the debugger's tracks are.
		if (EventUpdateRequested > 10)
		{
			EventUpdateRequested = 0;
			TraceServices::FAnalysisSessionReadScope ReadScope(*Session);
			if (const FCustomTraceProvider* Provider = GetProvider(*Session))
			{
				EventData->EventPoints.SetNum(0, EAllowShrinking::No);
				EventData->EventWindows.SetNum(0);

				const FColor DotColor = NameToColor(Path).ToFColor(true);
				const FText DisplayNameText = FText::FromString(DisplayName);

				Provider->EnumerateEvents(ActorId, [&](const FCustomEventRecord& Record) -> bool
					{
						if (Record.Path == Path)
						{
							EventData->EventPoints.Add({ Record.EventTime, DisplayNameText, DisplayNameText, DotColor });
						}
						return true;
					});
			}
		}

		bool bChanged = false;

		// Child paths one level below this one.
		{
			TArray<FString> ChildPaths;
			{
				TraceServices::FAnalysisSessionReadScope ReadScope(*Session);
				if (const FCustomTraceProvider* Provider = GetProvider(*Session))
				{
					Provider->EnumerateChildPaths(ActorId, Path, [&](const FString& ChildPath) -> bool
						{
							ChildPaths.Add(ChildPath);
							return true;
						});
				}
			}

			for (int32 Index = Children.Num() - 1; Index >= 0; --Index)
			{
				if (!ChildPaths.Contains(Children[Index]->GetPath()))
				{
					Children.RemoveAt(Index);
					bChanged = true;
				}
			}

			for (const FString& ChildPath : ChildPaths)
			{
				const bool bAlreadyExists = Children.ContainsByPredicate(
					[&](const TSharedPtr<FCustomRewindPathTrack>& Track) { return Track->GetPath() == ChildPath; });

				if (!bAlreadyExists)
				{
					Children.Add(MakeShared<FCustomRewindPathTrack>(ActorId, ChildPath));
					bChanged = true;
				}
			}

			// Paths arrive in first-recorded order, so sort to keep the tree stable.
			if (bChanged)
			{
				SortTracksByPath(Children);
			}
		}

		for (const TSharedPtr<FCustomRewindPathTrack>& Child : Children)
		{
			if (Child->Update())
			{
				bChanged = true;
			}
		}

		return bChanged;
	}


	// ======================================================================
	// FCustomRewindRootTrack
	// ======================================================================

	FCustomRewindRootTrack::FCustomRewindRootTrack(uint64 InActorId)
		: ActorId(InActorId)
	{
	}

	FSlateIcon FCustomRewindRootTrack::GetIconInternal()
	{
		return FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Info");
	}

	FText FCustomRewindRootTrack::GetDisplayNameInternal() const
	{
		return LOCTEXT("CustomTracks", "Custom Tracks");
	}

	FName FCustomRewindRootTrack::GetNameInternal() const
	{
		static const FName Name("CustomRewindRoot");
		return Name;
	}

	TConstArrayView<TSharedPtr<RewindDebugger::FRewindDebuggerTrack>>
		FCustomRewindRootTrack::GetChildrenInternal(TArray<TSharedPtr<RewindDebugger::FRewindDebuggerTrack>>& OutTracks) const
	{
		// See the note in FCustomRewindPathTrack: report children through OutTracks only.
		OutTracks.Reserve(OutTracks.Num() + Children.Num());

		for (const TSharedPtr<FCustomRewindPathTrack>& Child : Children)
		{
			OutTracks.Add(Child);
		}

		return {};
	}

	bool FCustomRewindRootTrack::UpdateInternal()
	{
		const IRewindDebugger* Debugger = IRewindDebugger::Instance();
		if (!Debugger)
		{
			return false;
		}

		const TraceServices::IAnalysisSession* Session = Debugger->GetAnalysisSession();
		if (!Session)
		{
			return false;
		}

		TArray<FString> TopLevelPaths;
		{
			TraceServices::FAnalysisSessionReadScope ReadScope(*Session);
			const FCustomTraceProvider* Provider = GetProvider(*Session);
			if (!Provider)
			{
				return false;
			}

			// An empty parent path yields the top-level segments.
			Provider->EnumerateChildPaths(ActorId, FString(), [&](const FString& ChildPath) -> bool
				{
					TopLevelPaths.Add(ChildPath);
					return true;
				});
		}

		bool bChanged = false;

		for (int32 Index = Children.Num() - 1; Index >= 0; --Index)
		{
			if (!TopLevelPaths.Contains(Children[Index]->GetPath()))
			{
				Children.RemoveAt(Index);
				bChanged = true;
			}
		}

		for (const FString& TopLevelPath : TopLevelPaths)
		{
			const bool bAlreadyExists = Children.ContainsByPredicate(
				[&](const TSharedPtr<FCustomRewindPathTrack>& Track) { return Track->GetPath() == TopLevelPath; });

			if (!bAlreadyExists)
			{
				Children.Add(MakeShared<FCustomRewindPathTrack>(ActorId, TopLevelPath));
				bChanged = true;
			}
		}

		if (bChanged)
		{
			SortTracksByPath(Children);
		}

		for (const TSharedPtr<FCustomRewindPathTrack>& Child : Children)
		{
			if (Child->Update())
			{
				bChanged = true;
			}
		}

		return bChanged;
	}


	// ======================================================================
	// FCustomRewindTrackCreator
	// ======================================================================

	namespace
	{
		const FName CreatorName("CustomRewindTracks");
	}

	FName FCustomRewindTrackCreator::GetTargetTypeNameInternal() const
	{
		static const FName Name("Actor");
		return Name;
	}

	FName FCustomRewindTrackCreator::GetNameInternal() const
	{
		return CreatorName;
	}

	void FCustomRewindTrackCreator::GetTrackTypesInternal(TArray<RewindDebugger::FRewindDebuggerTrackType>& OutTrackTypes) const
	{
		OutTrackTypes.Add({ CreatorName, LOCTEXT("Root", "Custom Tracks") });
	}

	TSharedPtr<RewindDebugger::FRewindDebuggerTrack>
		FCustomRewindTrackCreator::CreateTrackInternal(const RewindDebugger::FObjectId& Id) const
	{
		return MakeShared<FCustomRewindRootTrack>(Id.GetMainId());
	}

	bool FCustomRewindTrackCreator::HasDebugInfoInternal(const RewindDebugger::FObjectId& Id) const
	{
		const TraceServices::IAnalysisSession* Session = IRewindDebugger::Instance()->GetAnalysisSession();
		if (!Session)
		{
			return false;
		}

		TraceServices::FAnalysisSessionReadScope ReadScope(*Session);
		const FCustomTraceProvider* Provider = GetProvider(*Session);
		return Provider && Provider->HasData(Id.GetMainId());
	}

} // namespace UE::CustomRewindExtension

#undef LOCTEXT_NAMESPACE
#endif // CUSTOM_REWIND_TRACE_ENABLED

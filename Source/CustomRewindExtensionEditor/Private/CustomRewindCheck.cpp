//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//
//
// Headless verification harness: CustomRewind.Check <path-to.utrace>
//
// Analyses a recorded trace, then drives the analyzer, the provider, the property tree
// and the track hierarchy without any UI, so the editor side can be validated from a
// commandlet run.

#include "CustomRewindExtensionTrace.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "CustomRewindTrack.h"
#include "CustomTraceProvider.h"
#include "CustomRewindReflect.h"
#include "SCustomRewindPropertyView.h"

#include "Engine/Engine.h"

#include "HAL/IConsoleManager.h"
#include "IRewindDebugger.h"
#include "Modules/ModuleManager.h"
#include "RewindDebuggerTrack.h"
#include "TraceServices/AnalysisService.h"
#include "TraceServices/ITraceServicesModule.h"
#include "TraceServices/Model/AnalysisSession.h"
#include "TraceServices/Model/Frames.h"

DEFINE_LOG_CATEGORY_STATIC(LogCustomRewindCheck, Log, All);

namespace UE::CustomRewindExtension::Check
{

	// ======================================================================
	// Assertion harness
	// ======================================================================

	struct FResults
	{
		int32 Passed = 0;
		int32 Failed = 0;

		void Check(bool bCondition, const FString& What)
		{
			if (bCondition)
			{
				++Passed;
				UE_LOG(LogCustomRewindCheck, Display, TEXT("  PASS  %s"), *What);
			}
			else
			{
				++Failed;
				UE_LOG(LogCustomRewindCheck, Error, TEXT("  FAIL  %s"), *What);
			}
		}
	};


	// ======================================================================
	// Stand-in for the debugger singleton the tracks read from
	// ======================================================================

	/**
	 * The track classes reach for IRewindDebugger::Instance() to get the analysis session
	 * and the scrub time. InternalInstance is protected, so a derived class can install
	 * itself and feed them a loaded trace with no editor running.
	 */
	class FStubRewindDebugger : public IRewindDebugger
	{
	public:
		FStubRewindDebugger(TSharedPtr<const TraceServices::IAnalysisSession> InSession, double InScrubTime, double InDuration)
			: Session(InSession)
			, ScrubTime(InScrubTime)
			, TraceRange(TRange<double>(0.0, FMath::Max(InDuration, 1.0)))
			, ViewRange(TRange<double>(0.0, FMath::Max(InDuration, 1.0)))
		{
		}

		void Install() { InternalInstance = this; }
		static void Uninstall() { InternalInstance = nullptr; }

		void SetScrubTime(double InTime) override { ScrubTime = InTime; }

		//~ The handful the tracks actually use
		double GetScrubTime() const override { return ScrubTime; }
		const TraceServices::IAnalysisSession* GetAnalysisSession() const override { return Session.Get(); }
		TSharedPtr<const TraceServices::IAnalysisSession> GetAnalysisSessionAsShared() const override { return Session; }
		const TRange<double>& GetCurrentTraceRange() const override { return TraceRange; }
		const TRange<double>& GetCurrentViewRange() const override { return ViewRange; }
		double GetRecordingDuration() const override { return TraceRange.GetUpperBoundValue(); }
		double CurrentTraceTime() const override { return TraceRange.GetUpperBoundValue(); }

		//~ Everything else is inert
		bool CanStartRecording() const override { return false; }
		void StartRecording() const override {}
		void CenterViewOnTime(double) override {}
		TSharedPtr<UE::TraceBasedDebuggers::FSessionInfo> GetSelectedDebugSessionInfo() const override { return nullptr; }
		uint64 GetRootObjectId() const override { return 0; }
		TArray<TSharedPtr<FDebugObjectInfo>>& GetDebuggedObjects() override { return DebuggedObjects; }
		void SetObjectToDebug(RewindDebugger::FObjectId) override {}
		bool IsObjectCurrentlyDebugged(uint64) const override { return false; }
		TSharedPtr<FDebugObjectInfo> GetSelectedObject() const override { return nullptr; }
		TSharedPtr<RewindDebugger::FRewindDebuggerTrack> GetSelectedTrack() const override { return nullptr; }
		void SelectTrack(RewindDebugger::FObjectId) override {}
		bool GetRootObjectPosition(FVector&) const override { return false; }
		void SetRootObjectPosition(const TOptional<FVector>&) override {}
		UWorld* GetWorldToVisualize() const override { return nullptr; }
		bool IsRecording() const override { return false; }
		bool IsPIESimulating() const override { return false; }
		void OpenDetailsPanel() override {}
		const FObjectInfo* FindTypedOuterInfo(TNotNull<const UStruct*>, TNotNull<const IGameplayProvider*>, uint64) const override { return nullptr; }
		bool ShouldDisplayWorld(uint64) override { return true; }

	private:
		TSharedPtr<const TraceServices::IAnalysisSession> Session;
		double ScrubTime = 0.0;
		TRange<double> TraceRange;
		TRange<double> ViewRange;
		TArray<TSharedPtr<FDebugObjectInfo>> DebuggedObjects;
	};


	// ======================================================================
	// Checks
	// ======================================================================

	/** Recursively collects every track the tree view would generate a row for. */
	static void CollectTracks(const TSharedPtr<RewindDebugger::FRewindDebuggerTrack>& InTrack,
		TArray<RewindDebugger::FRewindDebuggerTrack*>& OutVisited, int32 Depth = 0)
	{
		if (Depth > 32)
		{
			UE_LOG(LogCustomRewindCheck, Error, TEXT("  Track hierarchy deeper than 32 levels - aborting walk (cycle?)"));
			return;
		}

		OutVisited.Add(InTrack.Get());

		InTrack->IterateSubTracks([&OutVisited, Depth](TSharedPtr<RewindDebugger::FRewindDebuggerTrack> SubTrack)
			{
				CollectTracks(SubTrack, OutVisited, Depth + 1);
			});
	}

	static void CheckProvider(const TraceServices::IAnalysisSession& InSession, FResults& Results)
	{
		UE_LOG(LogCustomRewindCheck, Display, TEXT("[Provider]"));

		TraceServices::FAnalysisSessionReadScope ReadScope(InSession);

		const FCustomTraceProvider* Provider = InSession.ReadProvider<FCustomTraceProvider>(FCustomTraceProvider::ProviderName);
		Results.Check(Provider != nullptr, TEXT("provider registered on the session"));
		if (!Provider)
		{
			return;
		}

		TArray<uint64> ObjectIds;
		Provider->EnumerateObjectIds([&ObjectIds](uint64 Id) { ObjectIds.Add(Id); });
		Results.Check(ObjectIds.Num() > 0, FString::Printf(TEXT("at least one object recorded data (found %d)"), ObjectIds.Num()));
		if (ObjectIds.IsEmpty())
		{
			return;
		}

		const uint64 ObjectId = ObjectIds[0];
		Results.Check(Provider->HasData(ObjectId), TEXT("HasData agrees with EnumerateObjectIds"));

		// Top-level paths
		TArray<FString> TopLevel;
		Provider->EnumerateChildPaths(ObjectId, FString(), [&TopLevel](const FString& Path) { TopLevel.Add(Path); return true; });
		Results.Check(TopLevel.Num() > 0, FString::Printf(TEXT("top-level paths discovered (%d): %s"), TopLevel.Num(), *FString::Join(TopLevel, TEXT(", "))));

		// Walk the whole path tree, checking parent/child consistency and termination.
		TSet<FString> Seen;
		TArray<FString> Queue = TopLevel;
		bool bChildrenWellFormed = true;
		int32 Guard = 0;

		while (!Queue.IsEmpty() && Guard++ < 10000)
		{
			const FString Current = Queue.Pop();
			if (Seen.Contains(Current))
			{
				bChildrenWellFormed = false;
				UE_LOG(LogCustomRewindCheck, Error, TEXT("  path '%s' reachable more than once"), *Current);
				continue;
			}
			Seen.Add(Current);

			Provider->EnumerateChildPaths(ObjectId, Current, [&](const FString& Child)
				{
					if (!Child.StartsWith(Current + TEXT("/")))
					{
						bChildrenWellFormed = false;
						UE_LOG(LogCustomRewindCheck, Error, TEXT("  '%s' listed as a child of '%s'"), *Child, *Current);
					}
					Queue.Add(Child);
					return true;
				});
		}

		Results.Check(bChildrenWellFormed, TEXT("path tree is acyclic and every child extends its parent"));
		Results.Check(Guard < 10000, TEXT("path tree walk terminated"));
		UE_LOG(LogCustomRewindCheck, Display, TEXT("  %d distinct paths: %s"), Seen.Num(), *FString::Join(Seen.Array(), TEXT(", ")));

		// Bars and their property spans
		int32 BarCount = 0;
		int32 ClosedBars = 0;
		int32 BarsWithProps = 0;
		bool bSpansValid = true;

		Provider->EnumerateBars(ObjectId, [&](const FCustomBarRecord& Record)
			{
				++BarCount;
				if (Record.EndTime >= 0.0)
				{
					++ClosedBars;
					if (Record.EndTime < Record.StartTime)
					{
						bSpansValid = false;
					}
				}

				const TArrayView<const FCustomRewindPropValue> Props = Provider->GetProps(ObjectId, Record.PropStart, Record.PropEnd);
				if (Props.Num() > 0)
				{
					++BarsWithProps;
				}
				if (Props.Num() != FMath::Max(0, Record.PropEnd - Record.PropStart))
				{
					bSpansValid = false;
				}
				return true;
			});

		Results.Check(BarCount > 0, FString::Printf(TEXT("bars recorded (%d, %d closed)"), BarCount, ClosedBars));
		Results.Check(ClosedBars > 0, TEXT("at least one bar was closed by CUSTOM_REWIND_BAR_END"));
		Results.Check(BarsWithProps > 0, FString::Printf(TEXT("bars carry properties (%d of %d)"), BarsWithProps, BarCount));
		Results.Check(bSpansValid, TEXT("bar times ordered and property spans resolve to the right count"));

		int32 EventCount = 0;
		int32 EventsWithProps = 0;
		Provider->EnumerateEvents(ObjectId, [&](const FCustomEventRecord& Record)
			{
				++EventCount;
				if (!Provider->GetProps(ObjectId, Record.PropStart, Record.PropEnd).IsEmpty())
				{
					++EventsWithProps;
				}
				return true;
			});

		Results.Check(EventCount > 0, FString::Printf(TEXT("events recorded (%d)"), EventCount));
		Results.Check(EventsWithProps > 0, FString::Printf(TEXT("events carry properties (%d of %d)"), EventsWithProps, EventCount));

		// Records sharing a moment must all be reported, not just one of them.
		{
			double SampleEventTime = -1.0;
			FString SamplePath;
			TMap<FString, int32> PerPathAtTime;

			Provider->EnumerateEvents(ObjectId, [&](const FCustomEventRecord& Record) -> bool
				{
					if (SampleEventTime < 0.0)
					{
						SampleEventTime = Record.EventTime;
						SamplePath = Record.Path;
					}
					if (Record.EventTime == SampleEventTime)
					{
						++PerPathAtTime.FindOrAdd(Record.Path);
					}
					return true;
				});

			// The profile clock has to actually arrive, or frame scoping silently matches nothing.
			double SampleProfileTime = 0.0;
			int32 EventsWithProfileTime = 0;
			int32 TotalEvents = 0;
			Provider->EnumerateEvents(ObjectId, [&](const FCustomEventRecord& Record) -> bool
				{
					++TotalEvents;
					if (Record.ProfileTime > 0.0)
					{
						++EventsWithProfileTime;
						if (Record.EventTime == SampleEventTime && Record.Path == SamplePath)
						{
							SampleProfileTime = Record.ProfileTime;
						}
					}
					return true;
				});

			Results.Check(EventsWithProfileTime == TotalEvents,
				FString::Printf(TEXT("every event carries a profile timestamp (%d/%d)"), EventsWithProfileTime, TotalEvents));
			Results.Check(SampleProfileTime > 0.0, TEXT("the sampled event has a usable profile time"));

			// Frame scoping needs both halves: recordings must contain frames, and a record's
			// profile time must land inside one. Either failing silently forces the sticky rule.
			TraceServices::FFrame Frame = {};
			bool bFrameFound = false;
			{
				const TraceServices::IFrameProvider& FrameProvider = TraceServices::ReadFrameProvider(InSession);
				const uint64 GameFrames = FrameProvider.GetFrameCount(TraceFrameType_Game);
				Results.Check(GameFrames > 0, FString::Printf(TEXT("recording contains game frames (%llu)"), GameFrames));

				bFrameFound = FrameProvider.GetFrameFromTime(TraceFrameType_Game, SampleProfileTime, Frame);
				Results.Check(bFrameFound, TEXT("a recorded event's profile time resolves to a frame"));
				if (bFrameFound)
				{
					Results.Check(SampleProfileTime >= Frame.StartTime && SampleProfileTime <= Frame.EndTime,
						FString::Printf(TEXT("event sits inside its frame (%.4f in [%.4f, %.4f])"),
							SampleProfileTime, Frame.StartTime, Frame.EndTime));
				}
			}

			// How long an instant record describes the timeline for.
			const TRange<double> CursorFrame = bFrameFound
				? TRange<double>::Inclusive(Frame.StartTime, Frame.EndTime)
				: TRange<double>::Empty();
			const double FrameDuration = bFrameFound ? (Frame.EndTime - Frame.StartTime) : 0.0;
			Results.Check(FrameDuration > 0.0, TEXT("the sampled frame has a usable duration"));

			// Bars come back alongside dots, so a track carrying both reports both. Count the
			// bars covering the sampled moment, or this expects too few on a mixed track.
			int32 BarsAtTime = 0;
			Provider->EnumerateBars(ObjectId, [&](const FCustomBarRecord& Record) -> bool
				{
					const bool bStillOpen = Record.EndTime < 0.0;
					if (Record.Path == SamplePath && Record.StartTime <= SampleEventTime
						&& (bStillOpen || Record.EndTime >= SampleEventTime))
					{
						++BarsAtTime;
					}
					return true;
				});

			int32 Reported = 0;
			Provider->EnumerateRecordsAtTime(ObjectId, SamplePath, SampleEventTime, CursorFrame,
				[&Reported](int32, int32) { ++Reported; });

			const int32 Expected = PerPathAtTime.FindRef(SamplePath) + BarsAtTime;
			Results.Check(Reported == Expected,
				FString::Printf(TEXT("all %d records sharing a moment on '%s' are reported (got %d)"),
					Expected, *SamplePath, Reported));
			Results.Check(Expected > 1,
				FString::Printf(TEXT("recording exercises the multi-record case (%d at once)"), Expected));

			// The rule that broke before: a dot must not read as current until the cursor has
			// reached it, however close it is.
			int32 BeforeDot = 0;
			Provider->EnumerateRecordsAtTime(ObjectId, SamplePath, SampleEventTime - (FrameDuration * 0.5), CursorFrame,
				[&BeforeDot](int32, int32) { ++BeforeDot; });
			Results.Check(BeforeDot == BarsAtTime,
				FString::Printf(TEXT("just before a dot only the %d spanning bars report (got %d)"), BarsAtTime, BeforeDot));

			// And it must stop reporting once the cursor is a whole frame past it.
			int32 AfterDot = 0;
			Provider->EnumerateRecordsAtTime(ObjectId, SamplePath, SampleEventTime + (FrameDuration * 2.0), CursorFrame,
				[&AfterDot](int32, int32) { ++AfterDot; });
			Results.Check(AfterDot <= BarsAtTime + PerPathAtTime.FindRef(SamplePath),
				TEXT("a dot stops reporting once the cursor is a frame past it"));

			// With no frame length the sticky rule must still return something, so a missing
			// frame provider can never blank the panel.
			int32 Fallback = 0;
			Provider->EnumerateRecordsAtTime(ObjectId, SamplePath, SampleEventTime + 5.0, TRange<double>::Empty(),
				[&Fallback](int32, int32) { ++Fallback; });
			Results.Check(Fallback > 0, TEXT("no frame length falls back instead of reporting nothing"));

			int32 BeforeAnything = 0;
			Provider->EnumerateRecordsAtTime(ObjectId, SamplePath, -1.0, TRange<double>::Empty(),
				[&BeforeAnything](int32, int32) { ++BeforeAnything; });
			Results.Check(BeforeAnything == 0, TEXT("nothing reported before the first record"));

			int32 WrongPath = 0;
			Provider->EnumerateRecordsAtTime(ObjectId, TEXT("Does/Not/Exist"), SampleEventTime, CursorFrame,
				[&WrongPath](int32, int32) { ++WrongPath; });
			Results.Check(WrongPath == 0, TEXT("records from other paths are not reported"));
		}

		// Out-of-range spans must come back empty rather than reading past the storage.
		Results.Check(Provider->GetProps(ObjectId, -5, 2).IsEmpty(), TEXT("negative property span rejected"));
		Results.Check(Provider->GetProps(ObjectId, 0, TNumericLimits<int32>::Max()).IsEmpty(), TEXT("oversized property span rejected"));
		Results.Check(Provider->GetProps(ObjectId, 3, 3).IsEmpty(), TEXT("empty property span rejected"));
		Results.Check(Provider->GetProps(0xDEADBEEF, 0, 1).IsEmpty(), TEXT("unknown object property span rejected"));
	}

	static void CheckPropNodes(const TraceServices::IAnalysisSession& InSession, FResults& Results)
	{
		UE_LOG(LogCustomRewindCheck, Display, TEXT("[Property tree]"));

		TraceServices::FAnalysisSessionReadScope ReadScope(InSession);

		const FCustomTraceProvider* Provider = InSession.ReadProvider<FCustomTraceProvider>(FCustomTraceProvider::ProviderName);
		if (!Provider)
		{
			return;
		}

		TArray<uint64> ObjectIds;
		Provider->EnumerateObjectIds([&ObjectIds](uint64 Id) { ObjectIds.Add(Id); });
		if (ObjectIds.IsEmpty())
		{
			return;
		}

		// The richest bar recorded, so the tree below has something to build from.
		TArrayView<const FCustomRewindPropValue> Best;
		Provider->EnumerateBars(ObjectIds[0], [&](const FCustomBarRecord& Record)
			{
				const TArrayView<const FCustomRewindPropValue> Props = Provider->GetProps(ObjectIds[0], Record.PropStart, Record.PropEnd);
				if (Props.Num() > Best.Num())
				{
					Best = Props;
				}
				return true;
			});

		Results.Check(Best.Num() > 0, FString::Printf(TEXT("found a bar with properties (%d rows)"), Best.Num()));
		if (Best.IsEmpty())
		{
			return;
		}

		const TArray<TSharedRef<FCustomRewindPropNode>> Roots = BuildPropNodes(Best);
		Results.Check(Roots.Num() > 0, FString::Printf(TEXT("nodes built (%d roots)"), Roots.Num()));

		// Every recorded row must appear exactly once in the tree.
		TArray<FCustomRewindPropNode*> Flat;
		TFunction<void(const TSharedRef<FCustomRewindPropNode>&, int32)> Walk =
			[&Flat, &Walk](const TSharedRef<FCustomRewindPropNode>& Node, int32 Depth)
			{
				if (Depth > 16)
				{
					return;
				}
				Flat.Add(&Node.Get());
				for (const TSharedRef<FCustomRewindPropNode>& Child : Node->Children)
				{
					Walk(Child, Depth + 1);
				}
			};

		for (const TSharedRef<FCustomRewindPropNode>& Root : Roots)
		{
			Walk(Root, 0);
		}

		Results.Check(Flat.Num() == Best.Num(),
			FString::Printf(TEXT("every recorded row appears in the tree (%d nodes for %d rows)"), Flat.Num(), Best.Num()));

		TSet<FCustomRewindPropNode*> Unique(Flat);
		Results.Check(Unique.Num() == Flat.Num(), TEXT("no node reachable through more than one parent"));

		const bool bAnyNested = Roots.Num() < Flat.Num();
		Results.Check(bAnyNested, TEXT("at least one row nested under a parent (groups/structs expanded)"));

		int32 NamedRows = 0;
		for (const FCustomRewindPropNode* Node : Flat)
		{
			if (!Node->Name.IsEmpty())
			{
				++NamedRows;
			}
		}
		Results.Check(NamedRows == Flat.Num(), FString::Printf(TEXT("every node has a name (%d/%d)"), NamedRows, Flat.Num()));

		FString Sample;
		for (int32 Index = 0; Index < FMath::Min(8, Flat.Num()); ++Index)
		{
			Sample += FString::Printf(TEXT("%s=%s  "), *Flat[Index]->Name.ToString(), *Flat[Index]->Value.ToString());
		}
		UE_LOG(LogCustomRewindCheck, Display, TEXT("  sample: %s"), *Sample);
	}

	/**
	 * Containers must expand into one row per element instead of collapsing to exported text.
	 * GEngine is a live object with a populated array-of-structs to reflect over.
	 */
	static void CheckContainerExpansion(FResults& Results)
	{
		UE_LOG(LogCustomRewindCheck, Display, TEXT("[Container expansion]"));

		if (!GEngine)
		{
			Results.Check(false, TEXT("GEngine available to reflect over"));
			return;
		}

		const TArray<FCustomRewindProp> Rows = FCustomRewindReflect::Gather(GEngine, { TEXT("NetDriverDefinitions") });
		Results.Check(Rows.Num() > 0, TEXT("reflected an array property"));
		if (Rows.IsEmpty())
		{
			return;
		}

		Results.Check(Rows[0].Type == ECustomRewindPropType::Header, TEXT("array reflected as an expandable header row"));
		Results.Check(Rows[0].Value.Contains(TEXT("element")),
			FString::Printf(TEXT("header states the element count ('%s')"), *Rows[0].Value));
		Results.Check(Rows.Num() > 1, FString::Printf(TEXT("array produced child rows (%d rows total)"), Rows.Num()));

		int32 Parented = 0;
		bool bIndicesValid = true;
		for (int32 Index = 1; Index < Rows.Num(); ++Index)
		{
			if (Rows[Index].ParentIndex >= 0)
			{
				++Parented;
			}
			// The tree builder relies on parents always sitting at an earlier index.
			if (Rows[Index].ParentIndex >= Index)
			{
				bIndicesValid = false;
			}
		}

		Results.Check(Parented == Rows.Num() - 1, TEXT("every child row is parented"));
		Results.Check(bIndicesValid, TEXT("parent indices always point backwards"));

		FString Shape;
		for (int32 Index = 0; Index < FMath::Min(6, Rows.Num()); ++Index)
		{
			Shape += FString::Printf(TEXT("%s(parent=%d) "), *Rows[Index].Name.ToString(), Rows[Index].ParentIndex);
		}
		UE_LOG(LogCustomRewindCheck, Display, TEXT("  shape: %s"), *Shape);
	}

	static void CheckTrackTree(TSharedPtr<const TraceServices::IAnalysisSession> InSession, FResults& Results)
	{
		UE_LOG(LogCustomRewindCheck, Display, TEXT("[Track hierarchy]"));

		uint64 ObjectId = 0;
		double ScrubTime = 0.0;
		double Duration = 0.0;
		{
			TraceServices::FAnalysisSessionReadScope ReadScope(*InSession);
			const FCustomTraceProvider* Provider = InSession->ReadProvider<FCustomTraceProvider>(FCustomTraceProvider::ProviderName);
			if (!Provider)
			{
				return;
			}

			TArray<uint64> ObjectIds;
			Provider->EnumerateObjectIds([&ObjectIds](uint64 Id) { ObjectIds.Add(Id); });
			if (ObjectIds.IsEmpty())
			{
				return;
			}

			ObjectId = ObjectIds[0];
			Duration = Provider->GetLatestRecordTime();
			ScrubTime = Duration * 0.5;
		}

		FStubRewindDebugger Stub(InSession, ScrubTime, Duration);
		Stub.Install();

		{
			TSharedPtr<RewindDebugger::FRewindDebuggerTrack> Root = MakeShared<FCustomRewindRootTrack>(ObjectId);

			// The tracks discover one level of children per Update, so pump until settled.
			int32 Iterations = 0;
			while (Root->Update() && Iterations++ < 16)
			{
			}
			Results.Check(Iterations < 16, FString::Printf(TEXT("track hierarchy settled after %d updates"), Iterations));

			TArray<RewindDebugger::FRewindDebuggerTrack*> Visited;
			CollectTracks(Root, Visited);

			TSet<RewindDebugger::FRewindDebuggerTrack*> Unique(Visited);
			Results.Check(Unique.Num() == Visited.Num(),
				FString::Printf(TEXT("each track generates exactly one row (%d visits, %d unique)"), Visited.Num(), Unique.Num()));

			Results.Check(Visited.Num() > 1, FString::Printf(TEXT("root has descendants (%d tracks total)"), Visited.Num()));

			FString Names;
			for (RewindDebugger::FRewindDebuggerTrack* Track : Visited)
			{
				Names += Track->GetDisplayName().ToString() + TEXT(" ");
			}
			UE_LOG(LogCustomRewindCheck, Display, TEXT("  tracks: %s"), *Names);

			// Track names are leaf segments, so the deepest recorded path must show up.
			bool bFoundLeaf = false;
			{
				TraceServices::FAnalysisSessionReadScope ReadScope(*InSession);
				if (const FCustomTraceProvider* Provider = InSession->ReadProvider<FCustomTraceProvider>(FCustomTraceProvider::ProviderName))
				{
					Provider->EnumerateBars(ObjectId, [&](const FCustomBarRecord& Record)
						{
							FString Leaf = Record.Path;
							int32 SlashIndex = INDEX_NONE;
							if (Leaf.FindLastChar(TEXT('/'), SlashIndex))
							{
								Leaf = Leaf.Mid(SlashIndex + 1);
							}
							for (RewindDebugger::FRewindDebuggerTrack* Track : Visited)
							{
								if (Track->GetDisplayName().ToString() == Leaf)
								{
									bFoundLeaf = true;
									return false;
								}
							}
							return true;
						});
				}
			}
			Results.Check(bFoundLeaf, TEXT("a recorded path has a matching track"));
		}

		FStubRewindDebugger::Uninstall();
	}

	static void Run(const TArray<FString>& Args)
	{
		if (Args.Num() < 1)
		{
			UE_LOG(LogCustomRewindCheck, Error, TEXT("Usage: CustomRewind.Check <path-to.utrace>"));
			return;
		}

		const FString TraceFile = Args[0].TrimQuotes();
		UE_LOG(LogCustomRewindCheck, Display, TEXT("=== CustomRewind.Check: %s ==="), *TraceFile);

		if (!IFileManager::Get().FileExists(*TraceFile))
		{
			UE_LOG(LogCustomRewindCheck, Error, TEXT("REWINDCHECK RESULT: FAILED (trace file not found)"));
			return;
		}

		ITraceServicesModule& TraceServicesModule = FModuleManager::LoadModuleChecked<ITraceServicesModule>("TraceServices");
		TSharedPtr<TraceServices::IAnalysisService> AnalysisService = TraceServicesModule.GetAnalysisService();
		if (!AnalysisService.IsValid())
		{
			UE_LOG(LogCustomRewindCheck, Error, TEXT("REWINDCHECK RESULT: FAILED (no analysis service)"));
			return;
		}

		TSharedPtr<const TraceServices::IAnalysisSession> Session = AnalysisService->StartAnalysis(*TraceFile);
		if (!Session.IsValid())
		{
			UE_LOG(LogCustomRewindCheck, Error, TEXT("REWINDCHECK RESULT: FAILED (analysis did not start)"));
			return;
		}

		Session->Wait();

		FResults Results;
		Results.Check(Session->IsAnalysisComplete(), TEXT("analysis ran to completion"));

		CheckProvider(*Session, Results);
		CheckPropNodes(*Session, Results);
		CheckContainerExpansion(Results);
		CheckTrackTree(Session, Results);

		UE_LOG(LogCustomRewindCheck, Display, TEXT("REWINDCHECK RESULT: %s (%d passed, %d failed)"),
			Results.Failed == 0 ? TEXT("PASSED") : TEXT("FAILED"), Results.Passed, Results.Failed);
	}

} // namespace UE::CustomRewindExtension::Check


static FAutoConsoleCommand GCustomRewindCheckCommand(
	TEXT("CustomRewind.Check"),
	TEXT("Analyse a .utrace and validate the Custom Rewind Extension provider, property tree and track hierarchy. Usage: CustomRewind.Check <path-to.utrace>"),
	FConsoleCommandWithArgsDelegate::CreateStatic(&UE::CustomRewindExtension::Check::Run));

#endif // CUSTOM_REWIND_TRACE_ENABLED

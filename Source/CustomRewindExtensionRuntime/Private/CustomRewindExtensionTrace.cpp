//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomRewindExtensionTrace.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "Components/ActorComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/CriticalSection.h"
#include "HAL/PlatformTime.h"
#include "Misc/ScopeLock.h"
#include "ObjectTrace.h"
#include "Templates/Casts.h"
#include "UObject/Class.h"
#include "UObject/Object.h"


UE_TRACE_CHANNEL_DEFINE(CustomRewindExtensionChannel);

// Strings are interned once and referenced by id, so a bar repeating every frame costs
// a handful of integers rather than its text.
UE_TRACE_EVENT_BEGIN(CustomRewindDebugger, StringId)
UE_TRACE_EVENT_FIELD(uint32, Id)
UE_TRACE_EVENT_FIELD(UE::Trace::AnsiString, Value)
UE_TRACE_EVENT_END()

// Properties ride along as parallel arrays on the owning event, so a record and its rows
// arrive atomically instead of needing correlation across threads.
UE_TRACE_EVENT_BEGIN(CustomRewindDebugger, BarBegin)
UE_TRACE_EVENT_FIELD(double, WorldTime)
UE_TRACE_EVENT_FIELD(uint64, Cycle)
UE_TRACE_EVENT_FIELD(uint64, ObjectId)
UE_TRACE_EVENT_FIELD(uint32, PathId)
UE_TRACE_EVENT_FIELD(uint32, AssetPathId)
UE_TRACE_EVENT_FIELD(uint32, ClassNameId)
UE_TRACE_EVENT_FIELD(bool, bIsBlueprint)
UE_TRACE_EVENT_FIELD(uint32[], PropNameIds)
UE_TRACE_EVENT_FIELD(uint32[], PropTypeNameIds)
UE_TRACE_EVENT_FIELD(uint32[], PropValueIds)
UE_TRACE_EVENT_FIELD(uint32[], PropAssetPathIds)
UE_TRACE_EVENT_FIELD(double[], PropNumerics)
UE_TRACE_EVENT_FIELD(int32[], PropParents)
UE_TRACE_EVENT_FIELD(uint8[], PropTypes)
UE_TRACE_EVENT_END()

UE_TRACE_EVENT_BEGIN(CustomRewindDebugger, BarEnd)
UE_TRACE_EVENT_FIELD(double, WorldTime)
UE_TRACE_EVENT_FIELD(uint64, ObjectId)
UE_TRACE_EVENT_FIELD(uint32, PathId)
UE_TRACE_EVENT_END()

UE_TRACE_EVENT_BEGIN(CustomRewindDebugger, EventMark)
UE_TRACE_EVENT_FIELD(double, WorldTime)
UE_TRACE_EVENT_FIELD(uint64, Cycle)
UE_TRACE_EVENT_FIELD(uint64, ObjectId)
UE_TRACE_EVENT_FIELD(uint32, PathId)
UE_TRACE_EVENT_FIELD(uint32, AssetPathId)
UE_TRACE_EVENT_FIELD(uint32, ClassNameId)
UE_TRACE_EVENT_FIELD(bool, bIsBlueprint)
UE_TRACE_EVENT_FIELD(uint32[], PropNameIds)
UE_TRACE_EVENT_FIELD(uint32[], PropTypeNameIds)
UE_TRACE_EVENT_FIELD(uint32[], PropValueIds)
UE_TRACE_EVENT_FIELD(uint32[], PropAssetPathIds)
UE_TRACE_EVENT_FIELD(double[], PropNumerics)
UE_TRACE_EVENT_FIELD(int32[], PropParents)
UE_TRACE_EVENT_FIELD(uint8[], PropTypes)
UE_TRACE_EVENT_END()


namespace UE::CustomRewindExtension
{

	const TCHAR* const FCustomRewindTrace::LoggerName = TEXT("CustomRewindDebugger");
	const TCHAR* const FCustomRewindTrace::ChannelName = TEXT("CustomRewindExtensionChannel");

	namespace
	{
		FCriticalSection GStringTableLock;
		TMap<FString, uint32> GStringIds;
		uint32 GNextStringId = 1; // 0 reads back as "no string"

		/**
		 * Returns the id for a string, tracing the string itself the first time it is seen.
		 * The emit happens under the lock so the StringId event can never trail the event that uses it.
		 */
		uint32 InternString(const FString& InString)
		{
			if (InString.IsEmpty())
			{
				return 0;
			}

			FScopeLock Lock(&GStringTableLock);

			if (const uint32* Existing = GStringIds.Find(InString))
			{
				return *Existing;
			}

			const uint32 NewId = GNextStringId++;
			GStringIds.Add(InString, NewId);

			const FTCHARToUTF8 Utf8(*InString);
			UE_TRACE_LOG(CustomRewindDebugger, StringId, CustomRewindExtensionChannel)
				<< StringId.Id(NewId)
				<< StringId.Value(Utf8.Get(), Utf8.Length());

			return NewId;
		}

		/** Property rows flattened into the parallel arrays the trace events carry. */
		struct FPropWireArrays
		{
			TArray<uint32, TInlineAllocator<8>> NameIds;
			TArray<uint32, TInlineAllocator<8>> TypeNameIds;
			TArray<uint32, TInlineAllocator<8>> ValueIds;
			TArray<uint32, TInlineAllocator<8>> AssetPathIds;
			TArray<double, TInlineAllocator<8>> Numerics;
			TArray<int32, TInlineAllocator<8>> Parents;
			TArray<uint8, TInlineAllocator<8>> Types;

			explicit FPropWireArrays(const FCustomRewindPropList& InProps)
			{
				const int32 Count = InProps.Props.Num();

				NameIds.Reserve(Count);
				TypeNameIds.Reserve(Count);
				ValueIds.Reserve(Count);
				AssetPathIds.Reserve(Count);
				Numerics.Reserve(Count);
				Parents.Reserve(Count);
				Types.Reserve(Count);

				for (const FCustomRewindProp& Prop : InProps.Props)
				{
					NameIds.Add(InternString(Prop.Name.ToString()));
					// Header rows carry no type; FName::ToString would spell that "None".
					TypeNameIds.Add(Prop.TypeName.IsNone() ? 0 : InternString(Prop.TypeName.ToString()));
					ValueIds.Add(InternString(Prop.Value));
					AssetPathIds.Add(InternString(Prop.AssetPath));
					Numerics.Add(Prop.Numeric);
					Parents.Add(Prop.ParentIndex);
					Types.Add(static_cast<uint8>(Prop.Type));
				}
			}
		};

		const AActor* ResolveOwningActor(const UObject* Object)
		{
			if (!Object)
			{
				return nullptr;
			}

			if (const AActor* Actor = Cast<AActor>(Object))
			{
				return Actor;
			}

			if (const UActorComponent* Component = Cast<UActorComponent>(Object))
			{
				return Component->GetOwner();
			}

			return Object->GetTypedOuter<AActor>();
		}

		/**
		 * Shared preamble for every record. Tracks hang off the context object's owning actor,
		 * which is what the debugger tree is keyed on, and a path that normalises to nothing has
		 * no track to appear under.
		 */
		bool ResolveRecordTarget(const UObject* ContextObject, const FCustomRewindTrackPath& Path,
			uint64& OutObjectId, double& OutWorldTime)
		{
			if (Path.GetPath().IsEmpty())
			{
				return false;
			}

			const AActor* Actor = ResolveOwningActor(ContextObject);
			if (!Actor)
			{
				return false;
			}

			const UWorld* World = Actor->GetWorld();
			if (!World)
			{
				return false;
			}

			TRACE_OBJECT(Actor);

			OutObjectId = FObjectTrace::GetObjectId(Actor);
			OutWorldTime = FObjectTrace::GetWorldElapsedTime(World);

			return true;
		}

	} // namespace


	void FCustomRewindTrace::BarBegin(const UObject* ContextObject, const FCustomRewindTrackPath& Path, const FCustomRewindPropList& Props)
	{
		uint64 ObjectId = 0;
		double WorldTime = 0.0;

		if (!ResolveRecordTarget(ContextObject, Path, ObjectId, WorldTime))
		{
			return;
		}

		// Intern before the log statement: interning emits its own StringId event, and nesting
		// that inside an event under construction loses one of them.
		const uint32 PathId = InternString(Path.GetPath());
		const uint32 AssetPathId = InternString(Path.GetAssetPath());
		const uint32 ClassNameId = InternString(Path.GetClassName());
		const FPropWireArrays Wire(Props);

		UE_TRACE_LOG(CustomRewindDebugger, BarBegin, CustomRewindExtensionChannel)
			<< BarBegin.WorldTime(WorldTime)
			<< BarBegin.Cycle(FPlatformTime::Cycles64())
			<< BarBegin.ObjectId(ObjectId)
			<< BarBegin.PathId(PathId)
			<< BarBegin.AssetPathId(AssetPathId)
			<< BarBegin.ClassNameId(ClassNameId)
			<< BarBegin.bIsBlueprint(Path.IsBlueprint())
			<< BarBegin.PropNameIds(Wire.NameIds.GetData(), Wire.NameIds.Num())
			<< BarBegin.PropTypeNameIds(Wire.TypeNameIds.GetData(), Wire.TypeNameIds.Num())
			<< BarBegin.PropValueIds(Wire.ValueIds.GetData(), Wire.ValueIds.Num())
			<< BarBegin.PropAssetPathIds(Wire.AssetPathIds.GetData(), Wire.AssetPathIds.Num())
			<< BarBegin.PropNumerics(Wire.Numerics.GetData(), Wire.Numerics.Num())
			<< BarBegin.PropParents(Wire.Parents.GetData(), Wire.Parents.Num())
			<< BarBegin.PropTypes(Wire.Types.GetData(), Wire.Types.Num());
	}


	void FCustomRewindTrace::BarEnd(const UObject* ContextObject, const FCustomRewindTrackPath& Path)
	{
		uint64 ObjectId = 0;
		double WorldTime = 0.0;

		if (!ResolveRecordTarget(ContextObject, Path, ObjectId, WorldTime))
		{
			return;
		}

		const uint32 PathId = InternString(Path.GetPath());

		UE_TRACE_LOG(CustomRewindDebugger, BarEnd, CustomRewindExtensionChannel)
			<< BarEnd.WorldTime(WorldTime)
			<< BarEnd.ObjectId(ObjectId)
			<< BarEnd.PathId(PathId);
	}


	void FCustomRewindTrace::Event(const UObject* ContextObject, const FCustomRewindTrackPath& Path, const FCustomRewindPropList& Props)
	{
		uint64 ObjectId = 0;
		double WorldTime = 0.0;

		if (!ResolveRecordTarget(ContextObject, Path, ObjectId, WorldTime))
		{
			return;
		}

		const uint32 PathId = InternString(Path.GetPath());
		const uint32 AssetPathId = InternString(Path.GetAssetPath());
		const uint32 ClassNameId = InternString(Path.GetClassName());
		const FPropWireArrays Wire(Props);

		UE_TRACE_LOG(CustomRewindDebugger, EventMark, CustomRewindExtensionChannel)
			<< EventMark.WorldTime(WorldTime)
			<< EventMark.Cycle(FPlatformTime::Cycles64())
			<< EventMark.ObjectId(ObjectId)
			<< EventMark.PathId(PathId)
			<< EventMark.AssetPathId(AssetPathId)
			<< EventMark.ClassNameId(ClassNameId)
			<< EventMark.bIsBlueprint(Path.IsBlueprint())
			<< EventMark.PropNameIds(Wire.NameIds.GetData(), Wire.NameIds.Num())
			<< EventMark.PropTypeNameIds(Wire.TypeNameIds.GetData(), Wire.TypeNameIds.Num())
			<< EventMark.PropValueIds(Wire.ValueIds.GetData(), Wire.ValueIds.Num())
			<< EventMark.PropAssetPathIds(Wire.AssetPathIds.GetData(), Wire.AssetPathIds.Num())
			<< EventMark.PropNumerics(Wire.Numerics.GetData(), Wire.Numerics.Num())
			<< EventMark.PropParents(Wire.Parents.GetData(), Wire.Parents.Num())
			<< EventMark.PropTypes(Wire.Types.GetData(), Wire.Types.Num());
	}


	void FCustomRewindTrace::ResetStringTable()
	{
		FScopeLock Lock(&GStringTableLock);
		GStringIds.Reset();
		GNextStringId = 1;
	}


	UObject* FCustomRewindTrace::GetClassBlueprintObject(const UClass* Class)
	{
#if WITH_EDITORONLY_DATA
		return Class ? Class->ClassGeneratedBy : nullptr;
#else
		// Cooked builds don't keep the generating asset, so nothing here is Blueprint-backed.
		return nullptr;
#endif // WITH_EDITORONLY_DATA
	}

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

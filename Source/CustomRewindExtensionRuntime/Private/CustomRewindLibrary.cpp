//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomRewindLibrary.h"

#include "CustomRewindExtensionDefines.h"
#include "GameFramework/Actor.h"

#if CUSTOM_REWIND_TRACE_ENABLED
#include "CustomRewindExtensionMacros.h"
#include "CustomRewindObjectNaming.h"
#endif

#include UE_INLINE_GENERATED_CPP_BY_NAME(CustomRewindLibrary)

namespace UE::CustomRewindExtension::BlueprintPrivate
{
	/** Joins a segment onto a path, ignoring empty ones so a missing pin can't leave "A//B". */
	void AppendSegment(FString& InOutPath, const FString& Segment)
	{
		FString Trimmed = Segment;
		Trimmed.TrimStartAndEndInline();

		if (Trimmed.IsEmpty())
		{
			return;
		}

		if (!InOutPath.IsEmpty())
		{
			InOutPath += TEXT("/");
		}
		InOutPath += Trimmed;
	}

	/** Adds an object as the leaf segment, carrying the metadata that names and links the track. */
	void AppendObject(FCustomRewindTrack& InOutTrack, const UObject* Object)
	{
		if (!Object)
		{
			return;
		}

#if CUSTOM_REWIND_TRACE_ENABLED
		AppendSegment(InOutTrack.Path, ObjectNaming::DeriveDisplayName(Object));
		InOutTrack.AssetPath = ObjectNaming::DeriveAssetPath(Object);
		InOutTrack.ClassName = ObjectNaming::DeriveClassName(Object);
		InOutTrack.bIsBlueprint = ObjectNaming::IsBlueprintGenerated(Object);
#else
		AppendSegment(InOutTrack.Path, Object->GetName());
#endif
	}

#if CUSTOM_REWIND_TRACE_ENABLED
	FCustomRewindTrackPath ToTrackPath(const FCustomRewindTrack& Track)
	{
		return FCustomRewindTrackPath(Track.Path, Track.AssetPath, Track.ClassName, Track.bIsBlueprint);
	}
#endif
}

using namespace UE::CustomRewindExtension;

const TCHAR* UCustomRewindLibrary::GetPropertyNameDelimiter()
{
	return TEXT("|");
}

FCustomRewindTrack UCustomRewindLibrary::MakeRewindTrack(const FString& Path)
{
	FCustomRewindTrack Track;
	BlueprintPrivate::AppendSegment(Track.Path, Path);
	return Track;
}

FCustomRewindTrack UCustomRewindLibrary::MakeRewindTrackWithObject(const FString& Path, UObject* Object)
{
	FCustomRewindTrack Track = MakeRewindTrack(Path);
	BlueprintPrivate::AppendObject(Track, Object);
	return Track;
}

FCustomRewindTrack UCustomRewindLibrary::AppendRewindSubTrack(const FCustomRewindTrack& Track, const FString& SubTrack)
{
	FCustomRewindTrack Result = Track;

	// The deepest segment is what names the track, so a string one leaves it without an
	// asset or icon rather than inheriting those of the track it sits under.
	if (!SubTrack.IsEmpty())
	{
		Result.AssetPath.Reset();
		Result.ClassName.Reset();
		Result.bIsBlueprint = false;
		BlueprintPrivate::AppendSegment(Result.Path, SubTrack);
	}

	return Result;
}

FCustomRewindTrack UCustomRewindLibrary::AppendRewindSubTrackWithObject(const FCustomRewindTrack& Track, UObject* Object)
{
	FCustomRewindTrack Result = Track;
	BlueprintPrivate::AppendObject(Result, Object);
	return Result;
}

void UCustomRewindLibrary::RewindBarEnd(AActor* ContextActor, const FCustomRewindTrack& Track)
{
#if CUSTOM_REWIND_TRACE_ENABLED
	if (UE_TRACE_CHANNELEXPR_IS_ENABLED(CustomRewindExtensionChannel))
	{
		FCustomRewindTrace::BarEnd(ContextActor, BlueprintPrivate::ToTrackPath(Track));
	}
#endif // CUSTOM_REWIND_TRACE_ENABLED
}

void UCustomRewindLibrary::RewindBarBegin(AActor* ContextActor, const FCustomRewindTrack& Track, const FString& PropertyNames)
{
	checkNoEntry();
}

void UCustomRewindLibrary::RewindEvent(AActor* ContextActor, const FCustomRewindTrack& Track, const FString& PropertyNames)
{
	checkNoEntry();
}

#if CUSTOM_REWIND_TRACE_ENABLED

namespace UE::CustomRewindExtension::BlueprintPrivate
{
	/**
	 * Reads the variadic wildcard arguments off the Blueprint stack into property rows.
	 * Each arrives as a live FProperty and value, which is what the reflection path already
	 * consumes, so a struct or container pin expands the same way it would from C++.
	 */
	void GatherStackProperties(FFrame& Stack, const FString& PackedNames, FCustomRewindPropList& OutProps)
	{
		TArray<FString> Labels;
		PackedNames.ParseIntoArray(Labels, UCustomRewindLibrary::GetPropertyNameDelimiter(), false);

		TArray<FCustomRewindProp> Rows;
		int32 ArgIndex = 0;

		while (*Stack.Code != EX_EndFunctionParms)
		{
			Stack.MostRecentProperty = nullptr;
			Stack.MostRecentPropertyAddress = nullptr;
			Stack.StepCompiledIn<FProperty>(nullptr);

			if (Stack.MostRecentProperty && Stack.MostRecentPropertyAddress)
			{
				const FName Label = Labels.IsValidIndex(ArgIndex) && !Labels[ArgIndex].IsEmpty()
					? FName(*Labels[ArgIndex])
					: FName(*FString::Printf(TEXT("Property %d"), ArgIndex));

				FCustomRewindReflect::GatherProperty(Rows, Label, Stack.MostRecentProperty, Stack.MostRecentPropertyAddress);
			}

			++ArgIndex;
		}

		OutProps.Append(Rows);
	}
}

#endif // CUSTOM_REWIND_TRACE_ENABLED

DEFINE_FUNCTION(UCustomRewindLibrary::execRewindBarBegin)
{
	P_GET_OBJECT(AActor, ContextActor);
	P_GET_STRUCT_REF(FCustomRewindTrack, Track);
	P_GET_PROPERTY_REF(FStrProperty, PropertyNames);

#if !CUSTOM_REWIND_TRACE_ENABLED
	// The thunk is kept so Blueprints still resolve the call, but nothing is read from it.
	(void)ContextActor;
	(void)Track;
	(void)PropertyNames;
#endif

#if CUSTOM_REWIND_TRACE_ENABLED
	FCustomRewindPropList Props;
	const bool bRecording = UE_TRACE_CHANNELEXPR_IS_ENABLED(CustomRewindExtensionChannel);
	if (bRecording)
	{
		BlueprintPrivate::GatherStackProperties(Stack, PropertyNames, Props);
	}
#endif // CUSTOM_REWIND_TRACE_ENABLED

	// Any wildcard arguments not read above still have to be stepped over.
	while (*Stack.Code != EX_EndFunctionParms)
	{
		Stack.StepCompiledIn<FProperty>(nullptr);
	}

	P_FINISH;

	P_NATIVE_BEGIN;
#if CUSTOM_REWIND_TRACE_ENABLED
	if (bRecording)
	{
		FCustomRewindTrace::BarBegin(ContextActor, BlueprintPrivate::ToTrackPath(Track), Props);
	}
#endif // CUSTOM_REWIND_TRACE_ENABLED
	P_NATIVE_END;
}

DEFINE_FUNCTION(UCustomRewindLibrary::execRewindEvent)
{
	P_GET_OBJECT(AActor, ContextActor);
	P_GET_STRUCT_REF(FCustomRewindTrack, Track);
	P_GET_PROPERTY_REF(FStrProperty, PropertyNames);

#if !CUSTOM_REWIND_TRACE_ENABLED
	// The thunk is kept so Blueprints still resolve the call, but nothing is read from it.
	(void)ContextActor;
	(void)Track;
	(void)PropertyNames;
#endif

#if CUSTOM_REWIND_TRACE_ENABLED
	FCustomRewindPropList Props;
	const bool bRecording = UE_TRACE_CHANNELEXPR_IS_ENABLED(CustomRewindExtensionChannel);
	if (bRecording)
	{
		BlueprintPrivate::GatherStackProperties(Stack, PropertyNames, Props);
	}
#endif // CUSTOM_REWIND_TRACE_ENABLED

	while (*Stack.Code != EX_EndFunctionParms)
	{
		Stack.StepCompiledIn<FProperty>(nullptr);
	}

	P_FINISH;

	P_NATIVE_BEGIN;
#if CUSTOM_REWIND_TRACE_ENABLED
	if (bRecording)
	{
		FCustomRewindTrace::Event(ContextActor, BlueprintPrivate::ToTrackPath(Track), Props);
	}
#endif // CUSTOM_REWIND_TRACE_ENABLED
	P_NATIVE_END;
}

//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"

#include "CustomRewindLibrary.generated.h"

class AActor;

/**
 * A track address built in Blueprint: "Group/Track/Sub", where segment 1 is the group,
 * segment 2 the track and segments 3 and beyond sub-tracks.
 *
 * Build one with Make Rewind Track and nest deeper with Append Rewind Sub Track, which is how
 * the C++ side composes a path out of mixed strings and objects.
 *
 * Kept separate from the internal path type because a Blueprint-facing struct has to exist
 * in every configuration, including those the extension is compiled out of.
 */
USTRUCT(BlueprintType)
struct FCustomRewindTrack
{
	GENERATED_BODY()

	/** Canonical "Group/Track/Sub" form. */
	UPROPERTY(BlueprintReadOnly, Category = "Custom Rewind Debugger")
	FString Path;

	/** Asset of the last object segment, if there was one. Drives double-click-to-open. */
	UPROPERTY()
	FString AssetPath;

	/** Class of the last object segment, if there was one. Drives the track icon. */
	UPROPERTY()
	FString ClassName;

	/** Whether the last object segment came from a Blueprint-generated class. */
	UPROPERTY()
	bool bIsBlueprint = false;
};

/**
 * Blueprint entry points for recording rewind tracks.
 *
 * The declarations are always compiled, even where the extension is not: a Blueprint that calls
 * them must keep loading in every configuration. The record functions are DevelopmentOnly, so
 * the Blueprint compiler strips the calls out of shipping rather than calling an empty body.
 *
 * The property arguments on the record functions are variadic wildcards supplied by the graph
 * nodes in CustomRewindExtensionUncooked; they are not callable from C++, which has the macros.
 */
UCLASS(MinimalAPI, meta = (ScriptName = "CustomRewindLibrary"))
class UCustomRewindLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:

	//~ Track addressing

	/** Builds a track from a "Group/Track/Sub" string, of any depth. */
	UFUNCTION(BlueprintPure, Category = "Custom Rewind Debugger", meta = (DisplayName = "Make Rewind Track"))
	static CUSTOMREWINDEXTENSIONRUNTIME_API FCustomRewindTrack MakeRewindTrack(const FString& Path);

	/** Builds a track whose leaf is named after an object, and takes that object's asset and icon. */
	UFUNCTION(BlueprintPure, Category = "Custom Rewind Debugger", meta = (DisplayName = "Make Rewind Track (Object)"))
	static CUSTOMREWINDEXTENSIONRUNTIME_API FCustomRewindTrack MakeRewindTrackWithObject(const FString& Path, UObject* Object);

	/**
	 * Nests a named sub-track under an existing one, to any depth.
	 * A named sub-track has no asset or icon of its own, so it drops those of the track above it.
	 */
	UFUNCTION(BlueprintPure, Category = "Custom Rewind Debugger", meta = (DisplayName = "Append Rewind Sub Track"))
	static CUSTOMREWINDEXTENSIONRUNTIME_API FCustomRewindTrack AppendRewindSubTrack(const FCustomRewindTrack& Track, const FString& SubTrack);

	/** Nests a sub-track named after an object, which also becomes the track's asset and icon. */
	UFUNCTION(BlueprintPure, Category = "Custom Rewind Debugger", meta = (DisplayName = "Append Rewind Sub Track (Object)"))
	static CUSTOMREWINDEXTENSIONRUNTIME_API FCustomRewindTrack AppendRewindSubTrackWithObject(const FCustomRewindTrack& Track, UObject* Object);

	//~ Recording

	/**
	 * Opens a duration bar on the addressed track.
	 *
	 * @param ContextActor		Actor the track hangs off.
	 * @param Track				Track to record on.
	 * @param PropertyNames		Row labels for the property pins, packed by the graph node.
	 */
	UFUNCTION(BlueprintCallable, CustomThunk, Category = "Custom Rewind Debugger",
		meta = (Variadic, DevelopmentOnly, DefaultToSelf = "ContextActor", HidePin = "PropertyNames", BlueprintInternalUseOnly = "true"))
	static void RewindBarBegin(AActor* ContextActor, const FCustomRewindTrack& Track, const FString& PropertyNames);
	DECLARE_FUNCTION(execRewindBarBegin);

	/** Closes the duration bar opened on the same track. */
	UFUNCTION(BlueprintCallable, Category = "Custom Rewind Debugger",
		meta = (DevelopmentOnly, DefaultToSelf = "ContextActor", BlueprintInternalUseOnly = "true"))
	static CUSTOMREWINDEXTENSIONRUNTIME_API void RewindBarEnd(AActor* ContextActor, const FCustomRewindTrack& Track);

	/** Emits a point event (a dot) on the addressed track. */
	UFUNCTION(BlueprintCallable, CustomThunk, Category = "Custom Rewind Debugger",
		meta = (Variadic, DevelopmentOnly, DefaultToSelf = "ContextActor", HidePin = "PropertyNames", BlueprintInternalUseOnly = "true"))
	static void RewindEvent(AActor* ContextActor, const FCustomRewindTrack& Track, const FString& PropertyNames);
	DECLARE_FUNCTION(execRewindEvent);

	/** Separates the packed row labels the graph nodes write into the hidden PropertyNames pin. */
	static CUSTOMREWINDEXTENSIONRUNTIME_API const TCHAR* GetPropertyNameDelimiter();
};

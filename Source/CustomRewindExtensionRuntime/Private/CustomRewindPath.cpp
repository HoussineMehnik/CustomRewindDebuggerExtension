//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomRewindPath.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "CustomRewindObjectNaming.h"
#include "UObject/Object.h"

namespace UE::CustomRewindExtension
{

	void FCustomRewindPathSegment::InitFromObject(const UObject* InObject)
	{
		Name = ObjectNaming::DeriveDisplayName(InObject);
		AssetPath = ObjectNaming::DeriveAssetPath(InObject);
		ClassName = ObjectNaming::DeriveClassName(InObject);
		bIsBlueprint = ObjectNaming::IsBlueprintGenerated(InObject);
	}

	void FCustomRewindTrackPath::InitFromString(const FString& InPath)
	{
		// Normalise away empty segments so "A//B" and "/A/B/" address the same track as "A/B".
		TArray<FString> Segments;
		InPath.ParseIntoArray(Segments, TEXT("/"), true);

		for (FString& Segment : Segments)
		{
			Segment.TrimStartAndEndInline();
		}

		Segments.RemoveAll([](const FString& Segment) { return Segment.IsEmpty(); });

		Path = FString::Join(Segments, TEXT("/"));
	}

	void FCustomRewindTrackPath::InitFromSegments(TArrayView<const FCustomRewindPathSegment> InSegments)
	{
		TArray<FString> Names;
		Names.Reserve(InSegments.Num());

		for (const FCustomRewindPathSegment& Segment : InSegments)
		{
			FString Trimmed = Segment.Name;
			Trimmed.TrimStartAndEndInline();

			if (!Trimmed.IsEmpty())
			{
				Names.Add(MoveTemp(Trimmed));
			}
		}

		Path = FString::Join(Names, TEXT("/"));

		// Only the leaf segment contributes asset/icon metadata for the track it names.
		if (InSegments.Num() > 0)
		{
			const FCustomRewindPathSegment& Leaf = InSegments[InSegments.Num() - 1];
			AssetPath = Leaf.AssetPath;
			ClassName = Leaf.ClassName;
			bIsBlueprint = Leaf.bIsBlueprint;
		}
	}

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

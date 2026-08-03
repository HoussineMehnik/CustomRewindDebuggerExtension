//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CoreMinimal.h"
#include "CustomRewindExtensionDefines.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include <initializer_list>
#include <type_traits>

class UObject;

namespace UE::CustomRewindExtension
{
	/** One level of a track path. Built from a string, or from an object we can name and link to an asset. */
	struct FCustomRewindPathSegment
	{
		FString Name;
		FString AssetPath;
		FString ClassName;
		bool bIsBlueprint = false;

		FCustomRewindPathSegment() = default;

		FCustomRewindPathSegment(const TCHAR* InName)
			: Name(InName ? InName : TEXT("")) {}

		FCustomRewindPathSegment(const FString& InName)
			: Name(InName) {}

		FCustomRewindPathSegment(FName InName)
			: Name(InName.ToString()) {}

		template <typename T>
		FCustomRewindPathSegment(const T* InObject)
		{
			static_assert(std::is_base_of_v<UObject, T>,
				"Track path segments must be strings or UObject-derived pointers.");
			InitFromObject(InObject);
		}

	private:
		CUSTOMREWINDEXTENSIONRUNTIME_API void InitFromObject(const UObject* InObject);
	};

	/**
	 * Addresses a track by depth: segment 1 is the group, 2 is the track, 3 and beyond are sub-tracks.
	 * Accepts a "Group/Track/Sub" string directly, or a segment list built with CUSTOM_REWIND_PATH.
	 */
	struct FCustomRewindTrackPath
	{
		FCustomRewindTrackPath(const TCHAR* InPath)
		{
			InitFromString(InPath ? InPath : TEXT(""));
		}

		FCustomRewindTrackPath(const FString& InPath)
		{
			InitFromString(InPath);
		}

		FCustomRewindTrackPath(FName InPath)
		{
			InitFromString(InPath.ToString());
		}

		/** Rebuilds a path that was already resolved elsewhere, keeping its leaf metadata. */
		FCustomRewindTrackPath(const FString& InPath, const FString& InAssetPath, const FString& InClassName, bool bInIsBlueprint)
			: AssetPath(InAssetPath)
			, ClassName(InClassName)
			, bIsBlueprint(bInIsBlueprint)
		{
			InitFromString(InPath);
		}

		FCustomRewindTrackPath(std::initializer_list<FCustomRewindPathSegment> InSegments)
		{
			InitFromSegments(MakeArrayView(InSegments.begin(), static_cast<int32>(InSegments.size())));
		}

		template <typename T>
		FCustomRewindTrackPath(const T* InObject)
		{
			static_assert(std::is_base_of_v<UObject, T>,
				"Track paths must be strings or UObject-derived pointers.");
			const FCustomRewindPathSegment Segment(InObject);
			InitFromSegments(MakeArrayView(&Segment, 1));
		}

		/** Canonical "Group/Track/Sub" form. */
		const FString& GetPath() const { return Path; }

		/** Asset path of the leaf segment, when it came from an object. Drives double-click-to-open. */
		const FString& GetAssetPath() const { return AssetPath; }

		/** Class name of the leaf segment, when it came from an object. Drives the track icon. */
		const FString& GetClassName() const { return ClassName; }

		/** True when the leaf segment came from a Blueprint-generated object. */
		bool IsBlueprint() const { return bIsBlueprint; }

	private:
		CUSTOMREWINDEXTENSIONRUNTIME_API void InitFromString(const FString& InPath);
		CUSTOMREWINDEXTENSIONRUNTIME_API void InitFromSegments(TArrayView<const FCustomRewindPathSegment> InSegments);

		FString Path;
		FString AssetPath;
		FString ClassName;
		bool bIsBlueprint = false;
	};

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CoreMinimal.h"
#include "CustomRewindExtensionDefines.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "CustomRewindProp.h"
#include "UObject/Class.h"

#include <initializer_list>

class UObject;

namespace UE::CustomRewindExtension
{
	struct FCustomRewindReflect
	{
		/**
		 * Captures the named UPROPERTYs off InObject by reflection.
		 * Struct properties expand one level into child rows; types we have no direct mapping for
		 * fall back to their exported text. Names that don't resolve are skipped.
		 */
		CUSTOMREWINDEXTENSIONRUNTIME_API static TArray<FCustomRewindProp> Gather(
			const UObject* InObject,
			std::initializer_list<const TCHAR*> InPropertyNames);

		/**
		 * Captures every UPROPERTY of a struct instance: a header row named InLabel, then one
		 * child row per field, expanded by the same rules Gather uses.
		 * Prefer MakeStruct, which derives InStruct from the value's type.
		 */
		CUSTOMREWINDEXTENSIONRUNTIME_API static TArray<FCustomRewindProp> GatherStruct(
			FName InLabel,
			const UScriptStruct* InStruct,
			const void* InStructMemory);

		/**
		 * Captures one live property value, appending to OutProps so several can be gathered
		 * into the same list. Used where the property is only known at runtime, such as a
		 * Blueprint wildcard pin.
		 */
		CUSTOMREWINDEXTENSIONRUNTIME_API static void GatherProperty(
			TArray<FCustomRewindProp>& OutProps,
			FName InLabel,
			const FProperty* InProperty,
			const void* InValuePtr);
	};

	/**
	 * Captures a struct instance by reflection, resolving its UScriptStruct from the C++ type.
	 * Works for any USTRUCT and for the engine's built-in reflected structs.
	 */
	template <typename StructType>
	TArray<FCustomRewindProp> MakeStruct(FName InName, const StructType& InStruct)
	{
		return FCustomRewindReflect::GatherStruct(InName, TBaseStructure<StructType>::Get(), &InStruct);
	}

	/**
	 * Nests every element of a runtime range of structs under a named header row, each element
	 * expanded by reflection. The struct counterpart of MakeList, which only takes primitives.
	 */
	template <typename RangeType>
	TArray<FCustomRewindProp> MakeStructList(FName InName, RangeType&& InRange)
	{
		TArray<FCustomRewindProp> Result;
		Result.Add(FCustomRewindProp::MakeHeader(InName));

		int32 Total = 0;
		int32 Shown = 0;

		for (auto&& Element : InRange)
		{
			++Total;
			if (Shown < MaxCustomRewindListElements)
			{
				TArray<FCustomRewindProp> ElementProps = MakeStruct(FName(*FString::Printf(TEXT("[%d]"), Shown)), Element);

				// The element's own header is parentless, so it becomes a child of ours;
				// everything below it keeps its shape, shifted onto our indices.
				const int32 Offset = Result.Num();
				for (FCustomRewindProp& Prop : ElementProps)
				{
					Prop.ParentIndex = (Prop.ParentIndex == INDEX_NONE) ? 0 : Prop.ParentIndex + Offset;
					Result.Add(MoveTemp(Prop));
				}
				++Shown;
			}
		}

		Result[0].Value = DescribeElementCount(Total, Shown);

		return Result;
	}

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

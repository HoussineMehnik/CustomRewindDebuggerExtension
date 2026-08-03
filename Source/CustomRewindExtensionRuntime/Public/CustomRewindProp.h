//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CoreMinimal.h"
#include "CustomRewindExtensionDefines.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "UObject/ObjectPtr.h"

#include <type_traits>

class UObject;

namespace UE::CustomRewindExtension
{
	/** Value kind carried by a single property row. */
	enum class ECustomRewindPropType : uint8
	{
		Header,		// groups the rows beneath it; Value is a summary such as an element count
		Bool,
		Int,
		Double,
		String,
		Object,		// Value holds the display name, AssetPath makes the row clickable
	};

	struct FCustomRewindProp;

	/** Fills OutProp from a UObject: display name, asset path and class name. */
	CUSTOMREWINDEXTENSIONRUNTIME_API void InitObjectProp(FCustomRewindProp& OutProp, FName InName, const UObject* InObject);

	/**
	 * One row of a bar's or event's property list.
	 * Rows are stored flat; ParentIndex is what builds the tree shown in the details panel.
	 */
	struct FCustomRewindProp
	{
		FName Name;
		FName TypeName;
		ECustomRewindPropType Type = ECustomRewindPropType::String;
		double Numeric = 0.0;
		FString Value;
		FString AssetPath;
		int32 ParentIndex = INDEX_NONE;

		FCustomRewindProp() = default;

		FCustomRewindProp(FName InName, bool bInValue)
			: Name(InName), TypeName(TEXT("bool")), Type(ECustomRewindPropType::Bool), Numeric(bInValue ? 1.0 : 0.0) {}

		FCustomRewindProp(FName InName, int32 InValue)
			: Name(InName), TypeName(TEXT("int32")), Type(ECustomRewindPropType::Int), Numeric(static_cast<double>(InValue)) {}

		FCustomRewindProp(FName InName, int64 InValue)
			: Name(InName), TypeName(TEXT("int64")), Type(ECustomRewindPropType::Int), Numeric(static_cast<double>(InValue)) {}

		FCustomRewindProp(FName InName, uint32 InValue)
			: Name(InName), TypeName(TEXT("uint32")), Type(ECustomRewindPropType::Int), Numeric(static_cast<double>(InValue)) {}

		FCustomRewindProp(FName InName, uint64 InValue)
			: Name(InName), TypeName(TEXT("uint64")), Type(ECustomRewindPropType::Int), Numeric(static_cast<double>(InValue)) {}

		FCustomRewindProp(FName InName, float InValue)
			: Name(InName), TypeName(TEXT("float")), Type(ECustomRewindPropType::Double), Numeric(static_cast<double>(InValue)) {}

		FCustomRewindProp(FName InName, double InValue)
			: Name(InName), TypeName(TEXT("double")), Type(ECustomRewindPropType::Double), Numeric(InValue) {}

		FCustomRewindProp(FName InName, const FString& InValue)
			: Name(InName), TypeName(TEXT("FString")), Type(ECustomRewindPropType::String), Value(InValue) {}

		FCustomRewindProp(FName InName, const TCHAR* InValue)
			: Name(InName), TypeName(TEXT("FString")), Type(ECustomRewindPropType::String), Value(InValue ? InValue : TEXT("")) {}

		FCustomRewindProp(FName InName, FName InValue)
			: Name(InName), TypeName(TEXT("FName")), Type(ECustomRewindPropType::String), Value(InValue.ToString()) {}

		FCustomRewindProp(FName InName, const FText& InValue)
			: Name(InName), TypeName(TEXT("FText")), Type(ECustomRewindPropType::String), Value(InValue.ToString()) {}

		FCustomRewindProp(FName InName, const FVector& InValue)
			: Name(InName), TypeName(TEXT("FVector")), Type(ECustomRewindPropType::String), Value(InValue.ToString()) {}

		FCustomRewindProp(FName InName, const FVector2D& InValue)
			: Name(InName), TypeName(TEXT("FVector2D")), Type(ECustomRewindPropType::String), Value(InValue.ToString()) {}

		FCustomRewindProp(FName InName, const FRotator& InValue)
			: Name(InName), TypeName(TEXT("FRotator")), Type(ECustomRewindPropType::String), Value(InValue.ToString()) {}

		FCustomRewindProp(FName InName, const FTransform& InValue)
			: Name(InName), TypeName(TEXT("FTransform")), Type(ECustomRewindPropType::String), Value(InValue.ToString()) {}

		/**
		 * Any pointer lands here rather than silently converting to the bool overload.
		 * UObject-derived pointers become a clickable object row; anything else is a compile error.
		 */
		template <typename T>
		FCustomRewindProp(FName InName, const T* InObject)
		{
			static_assert(std::is_base_of_v<UObject, T>,
				"Rewind properties only accept UObject-derived pointers. Pass a value type, or dereference the pointer.");
			InitObjectProp(*this, InName, InObject);
		}

		/** UPROPERTYs hold their references as TObjectPtr, so accept those directly too. */
		template <typename T>
		FCustomRewindProp(FName InName, const TObjectPtr<T>& InObject)
		{
			static_assert(std::is_base_of_v<UObject, T>,
				"Rewind properties only accept UObject-derived object pointers.");
			InitObjectProp(*this, InName, InObject.Get());
		}

		/** A grouping row; give its children this row's index as ParentIndex. */
		static FCustomRewindProp MakeHeader(FName InName)
		{
			FCustomRewindProp Prop;
			Prop.Name = InName;
			Prop.Type = ECustomRewindPropType::Header;
			return Prop;
		}
	};

	/** Flat, ordered set of property rows gathered from one macro call site. */
	struct FCustomRewindPropList
	{
		TArray<FCustomRewindProp, TInlineAllocator<8>> Props;

		void Append(const FCustomRewindProp& InProp)
		{
			Props.Add(InProp);
		}

		void Append(FCustomRewindProp&& InProp)
		{
			Props.Add(MoveTemp(InProp));
		}

		/** Appends a gathered block, rebasing its internal ParentIndex links onto our own indices. */
		void Append(TArrayView<const FCustomRewindProp> InProps)
		{
			const int32 Offset = Props.Num();
			Props.Reserve(Offset + InProps.Num());

			for (const FCustomRewindProp& Incoming : InProps)
			{
				FCustomRewindProp& Added = Props.Add_GetRef(Incoming);
				if (Added.ParentIndex != INDEX_NONE)
				{
					Added.ParentIndex += Offset;
				}
			}
		}
	};

	/** Folds a variadic mix of single properties and gathered blocks into one list. */
	template <typename... TArgs>
	FCustomRewindPropList MakePropList(TArgs&&... InArgs)
	{
		FCustomRewindPropList List;
		(List.Append(Forward<TArgs>(InArgs)), ...);
		return List;
	}

	/** Upper bound on rows emitted per container, so a large one can't flood the trace. */
	inline constexpr int32 MaxCustomRewindListElements = 64;

	/** Header text for a container row, noting when the listing was truncated. */
	inline FString DescribeElementCount(int32 InTotal, int32 InShown)
	{
		return (InShown < InTotal)
			? FString::Printf(TEXT("%d elements (first %d shown)"), InTotal, InShown)
			: FString::Printf(TEXT("%d elements"), InTotal);
	}

	/**
	 * Nests every element of a runtime range under a named header row.
	 * Use this for containers whose size isn't known at the call site; the element type just
	 * has to be something FCustomRewindProp accepts, so convert exotic types to a primitive first.
	 */
	template <typename RangeType>
	TArray<FCustomRewindProp> MakeList(FName InName, RangeType&& InRange)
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
				FCustomRewindProp Child(FName(*FString::Printf(TEXT("[%d]"), Shown)), Element);
				Child.ParentIndex = 0;
				Result.Add(MoveTemp(Child));
				++Shown;
			}
		}

		Result[0].Value = DescribeElementCount(Total, Shown);

		return Result;
	}

	/** Wraps a list of rows under a named header row, so they nest in the details tree. */
	inline TArray<FCustomRewindProp> MakeGroup(FName InName, FCustomRewindPropList InList)
	{
		TArray<FCustomRewindProp> Result;
		Result.Reserve(InList.Props.Num() + 1);
		Result.Add(FCustomRewindProp::MakeHeader(InName));

		// The header lands at index 0, so everything shifts by one and previously
		// parentless rows become its direct children.
		for (FCustomRewindProp& Prop : InList.Props)
		{
			Prop.ParentIndex = (Prop.ParentIndex == INDEX_NONE) ? 0 : Prop.ParentIndex + 1;
			Result.Add(MoveTemp(Prop));
		}

		return Result;
	}

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

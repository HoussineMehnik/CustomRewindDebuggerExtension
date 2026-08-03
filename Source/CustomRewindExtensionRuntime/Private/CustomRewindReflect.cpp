//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomRewindReflect.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "UObject/Class.h"
#include "UObject/EnumProperty.h"
#include "UObject/Object.h"
#include "UObject/StrProperty.h"
#include "UObject/TextProperty.h"
#include "UObject/UnrealType.h"

namespace UE::CustomRewindExtension
{
	namespace
	{
		/**
		 * How far structs and containers expand into child rows. Three levels covers the
		 * realistic shapes (array of structs, struct holding an array) without runaway trees.
		 */
		constexpr int32 MaxExpansionDepth = 3;

		void AppendPropertyRow(
			TArray<FCustomRewindProp>& OutProps,
			FName InLabel,
			const FProperty* InProperty,
			const void* InValuePtr,
			const UObject* InOwner,
			int32 InParentIndex,
			int32 InDepth)
		{
			FCustomRewindProp Prop;
			Prop.Name = InLabel;
			Prop.TypeName = FName(*InProperty->GetCPPType());
			Prop.ParentIndex = InParentIndex;

			// Enums read far better as their exported name than as the backing integer,
			// so they skip the numeric path below and fall through to exported text.
			const FByteProperty* ByteProperty = CastField<FByteProperty>(InProperty);
			const bool bIsEnum =
				CastField<FEnumProperty>(InProperty) != nullptr ||
				(ByteProperty != nullptr && ByteProperty->Enum != nullptr);

			if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(InProperty))
			{
				Prop.Type = ECustomRewindPropType::Bool;
				Prop.Numeric = BoolProperty->GetPropertyValue(InValuePtr) ? 1.0 : 0.0;
				OutProps.Add(MoveTemp(Prop));
				return;
			}

			if (!bIsEnum)
			{
				if (const FNumericProperty* NumericProperty = CastField<FNumericProperty>(InProperty))
				{
					if (NumericProperty->IsFloatingPoint())
					{
						Prop.Type = ECustomRewindPropType::Double;
						Prop.Numeric = NumericProperty->GetFloatingPointPropertyValue(InValuePtr);
					}
					else
					{
						Prop.Type = ECustomRewindPropType::Int;
						Prop.Numeric = static_cast<double>(NumericProperty->GetSignedIntPropertyValue(InValuePtr));
					}
					OutProps.Add(MoveTemp(Prop));
					return;
				}
			}

			if (const FStrProperty* StrProperty = CastField<FStrProperty>(InProperty))
			{
				Prop.Type = ECustomRewindPropType::String;
				Prop.Value = StrProperty->GetPropertyValue(InValuePtr);
				OutProps.Add(MoveTemp(Prop));
				return;
			}

			if (const FNameProperty* NameProperty = CastField<FNameProperty>(InProperty))
			{
				Prop.Type = ECustomRewindPropType::String;
				Prop.Value = NameProperty->GetPropertyValue(InValuePtr).ToString();
				OutProps.Add(MoveTemp(Prop));
				return;
			}

			if (const FTextProperty* TextProperty = CastField<FTextProperty>(InProperty))
			{
				Prop.Type = ECustomRewindPropType::String;
				Prop.Value = TextProperty->GetPropertyValue(InValuePtr).ToString();
				OutProps.Add(MoveTemp(Prop));
				return;
			}

			if (const FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(InProperty))
			{
				InitObjectProp(Prop, InLabel, ObjectProperty->GetObjectPropertyValue(InValuePtr));
				Prop.ParentIndex = InParentIndex;
				OutProps.Add(MoveTemp(Prop));
				return;
			}

			if (const FStructProperty* StructProperty = CastField<FStructProperty>(InProperty))
			{
				if (InDepth < MaxExpansionDepth)
				{
					Prop.Type = ECustomRewindPropType::Header;
					const int32 HeaderIndex = OutProps.Add(MoveTemp(Prop));

					for (TFieldIterator<FProperty> It(StructProperty->Struct); It; ++It)
					{
						const FProperty* Inner = *It;
						AppendPropertyRow(
							OutProps,
							Inner->GetFName(),
							Inner,
							Inner->ContainerPtrToValuePtr<void>(InValuePtr),
							InOwner,
							HeaderIndex,
							InDepth + 1);
					}
					return;
				}

				// Past the depth limit the struct collapses to its exported text.
			}

			// Containers expand into one child row per element, so each element keeps its own
			// type: object elements stay clickable, struct elements expand again, and so on.
			if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(InProperty))
			{
				if (InDepth < MaxExpansionDepth)
				{
					FScriptArrayHelper Helper(ArrayProperty, InValuePtr);
					const int32 Num = Helper.Num();
					const int32 Shown = FMath::Min(Num, MaxCustomRewindListElements);

					Prop.Type = ECustomRewindPropType::Header;
					Prop.Value = DescribeElementCount(Num, Shown);
					const int32 HeaderIndex = OutProps.Add(MoveTemp(Prop));

					for (int32 Index = 0; Index < Shown; ++Index)
					{
						AppendPropertyRow(
							OutProps,
							FName(*FString::Printf(TEXT("[%d]"), Index)),
							ArrayProperty->Inner,
							Helper.GetRawPtr(Index),
							InOwner,
							HeaderIndex,
							InDepth + 1);
					}
					return;
				}
			}

			if (const FSetProperty* SetProperty = CastField<FSetProperty>(InProperty))
			{
				if (InDepth < MaxExpansionDepth)
				{
					FScriptSetHelper Helper(SetProperty, InValuePtr);
					const int32 Num = Helper.Num();
					const int32 Shown = FMath::Min(Num, MaxCustomRewindListElements);

					Prop.Type = ECustomRewindPropType::Header;
					Prop.Value = DescribeElementCount(Num, Shown);
					const int32 HeaderIndex = OutProps.Add(MoveTemp(Prop));

					// Set storage is sparse, so walk the whole index range and skip the holes.
					int32 Emitted = 0;
					for (int32 Index = 0; Index < Helper.GetMaxIndex() && Emitted < Shown; ++Index)
					{
						if (!Helper.IsValidIndex(Index))
						{
							continue;
						}

						AppendPropertyRow(
							OutProps,
							FName(*FString::Printf(TEXT("[%d]"), Emitted)),
							SetProperty->ElementProp,
							Helper.GetElementPtr(Index),
							InOwner,
							HeaderIndex,
							InDepth + 1);
						++Emitted;
					}
					return;
				}
			}

			if (const FMapProperty* MapProperty = CastField<FMapProperty>(InProperty))
			{
				if (InDepth < MaxExpansionDepth)
				{
					FScriptMapHelper Helper(MapProperty, InValuePtr);
					const int32 Num = Helper.Num();
					const int32 Shown = FMath::Min(Num, MaxCustomRewindListElements);

					Prop.Type = ECustomRewindPropType::Header;
					Prop.Value = DescribeElementCount(Num, Shown);
					const int32 HeaderIndex = OutProps.Add(MoveTemp(Prop));

					int32 Emitted = 0;
					for (int32 Index = 0; Index < Helper.GetMaxIndex() && Emitted < Shown; ++Index)
					{
						if (!Helper.IsValidIndex(Index))
						{
							continue;
						}

						// The key becomes the row label; the value keeps its own type.
						FString KeyText;
						MapProperty->KeyProp->ExportTextItem_Direct(
							KeyText, Helper.GetKeyPtr(Index), nullptr, const_cast<UObject*>(InOwner), PPF_None);

						AppendPropertyRow(
							OutProps,
							FName(*KeyText),
							MapProperty->ValueProp,
							Helper.GetValuePtr(Index),
							InOwner,
							HeaderIndex,
							InDepth + 1);
						++Emitted;
					}
					return;
				}
			}

			Prop.Type = ECustomRewindPropType::String;
			InProperty->ExportTextItem_Direct(Prop.Value, InValuePtr, nullptr, const_cast<UObject*>(InOwner), PPF_None);
			OutProps.Add(MoveTemp(Prop));
		}

	} // namespace

	TArray<FCustomRewindProp> FCustomRewindReflect::Gather(const UObject* InObject, std::initializer_list<const TCHAR*> InPropertyNames)
	{
		TArray<FCustomRewindProp> Result;

		if (!InObject)
		{
			return Result;
		}

		const UClass* Class = InObject->GetClass();
		Result.Reserve(static_cast<int32>(InPropertyNames.size()));

		for (const TCHAR* PropertyName : InPropertyNames)
		{
			if (!PropertyName || *PropertyName == TEXT('\0'))
			{
				continue;
			}

			const FName Name(PropertyName);
			const FProperty* Property = Class->FindPropertyByName(Name);

			if (!Property)
			{
				continue;
			}

			AppendPropertyRow(
				Result,
				Name,
				Property,
				Property->ContainerPtrToValuePtr<void>(InObject),
				InObject,
				INDEX_NONE,
				0);
		}

		return Result;
	}

	void FCustomRewindReflect::GatherProperty(
		TArray<FCustomRewindProp>& OutProps, FName InLabel, const FProperty* InProperty, const void* InValuePtr)
	{
		if (!InProperty || !InValuePtr)
		{
			return;
		}

		AppendPropertyRow(OutProps, InLabel, InProperty, InValuePtr, nullptr, INDEX_NONE, 0);
	}

	TArray<FCustomRewindProp> FCustomRewindReflect::GatherStruct(
		FName InLabel, const UScriptStruct* InStruct, const void* InStructMemory)
	{
		TArray<FCustomRewindProp> Result;

		if (!InStruct || !InStructMemory)
		{
			return Result;
		}

		FCustomRewindProp Header = FCustomRewindProp::MakeHeader(InLabel);
		Header.TypeName = FName(*InStruct->GetStructCPPName());
		const int32 HeaderIndex = Result.Add(MoveTemp(Header));

		// Depth 1, not 0: the header is the first level, so nested structs get the same
		// expansion budget they would have had as a field on an object.
		for (TFieldIterator<FProperty> It(InStruct); It; ++It)
		{
			const FProperty* Property = *It;
			AppendPropertyRow(
				Result,
				Property->GetFName(),
				Property,
				Property->ContainerPtrToValuePtr<void>(InStructMemory),
				nullptr,
				HeaderIndex,
				1);
		}

		return Result;
	}

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

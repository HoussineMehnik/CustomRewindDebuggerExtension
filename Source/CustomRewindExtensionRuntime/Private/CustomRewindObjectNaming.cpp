//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomRewindObjectNaming.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "CustomRewindExtensionTrace.h"
#include "Templates/Casts.h"
#include "UObject/Class.h"
#include "UObject/Object.h"

namespace UE::CustomRewindExtension::ObjectNaming
{

	FString DeriveDisplayName(const UObject* Object)
	{
		if (!Object)
		{
			return NullObjectName;
		}

		if (Object->IsAsset())
		{
			return Object->GetName();
		}

		const UClass* Class = Object->GetClass();

		if (const UObject* GeneratedBy = FCustomRewindTrace::GetClassBlueprintObject(Class))
		{
			return GeneratedBy->GetName();
		}

		return Class->GetName();
	}

	FString DeriveAssetPath(const UObject* Object)
	{
		if (!Object)
		{
			return FString();
		}

		if (Object->IsAsset())
		{
			return Object->GetPathName();
		}

		if (const UClass* AsClass = Cast<UClass>(Object))
		{
			if (const UObject* GeneratedBy = FCustomRewindTrace::GetClassBlueprintObject(AsClass))
			{
				return GeneratedBy->GetPathName();
			}
			return FString();
		}

		if (const UObject* GeneratedBy = FCustomRewindTrace::GetClassBlueprintObject(Object->GetClass()))
		{
			return GeneratedBy->GetPathName();
		}

		return FString();
	}

	FString DeriveClassName(const UObject* Object)
	{
		return Object ? Object->GetClass()->GetName() : FString();
	}

	bool IsBlueprintGenerated(const UObject* Object)
	{
		return Object && FCustomRewindTrace::GetClassBlueprintObject(Object->GetClass()) != nullptr;
	}

} // namespace UE::CustomRewindExtension::ObjectNaming

#endif // CUSTOM_REWIND_TRACE_ENABLED

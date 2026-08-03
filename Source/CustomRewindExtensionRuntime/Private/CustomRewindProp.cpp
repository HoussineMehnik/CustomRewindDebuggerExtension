//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomRewindProp.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "CustomRewindObjectNaming.h"
#include "UObject/Class.h"
#include "UObject/Object.h"

namespace UE::CustomRewindExtension
{

	void InitObjectProp(FCustomRewindProp& OutProp, FName InName, const UObject* InObject)
	{
		OutProp.Name = InName;
		OutProp.Type = ECustomRewindPropType::Object;

		if (!InObject)
		{
			OutProp.TypeName = TEXT("UObject");
			OutProp.Value = ObjectNaming::NullObjectName;
			return;
		}

		OutProp.TypeName = InObject->GetClass()->GetFName();
		OutProp.Value = ObjectNaming::DeriveDisplayName(InObject);
		OutProp.AssetPath = ObjectNaming::DeriveAssetPath(InObject);
	}

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

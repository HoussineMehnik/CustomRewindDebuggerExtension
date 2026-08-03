//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CoreMinimal.h"
#include "CustomRewindExtensionDefines.h"

#if CUSTOM_REWIND_TRACE_ENABLED

class UObject;

namespace UE::CustomRewindExtension::ObjectNaming
{
	/** What a null object reference reads as, everywhere one can appear. */
	inline const TCHAR* NullObjectName = TEXT("None");

	/** Asset name, generating-blueprint name, or class name - whichever fits the object. */
	FString DeriveDisplayName(const UObject* Object);

	/** Path to the asset the object represents or was generated from; empty for plain instances. */
	FString DeriveAssetPath(const UObject* Object);

	/** Name of the object's class, used to look up its editor icon. */
	FString DeriveClassName(const UObject* Object);

	/** True when the object's class was generated from a Blueprint, which has its own icon. */
	bool IsBlueprintGenerated(const UObject* Object);

} // namespace UE::CustomRewindExtension::ObjectNaming

#endif // CUSTOM_REWIND_TRACE_ENABLED

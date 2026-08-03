//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CoreMinimal.h"
#include "CustomRewindExtensionDefines.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "Trace/Trace.h"
#include "CustomRewindPath.h"
#include "CustomRewindProp.h"

UE_TRACE_CHANNEL_EXTERN(CustomRewindExtensionChannel, CUSTOMREWINDEXTENSIONRUNTIME_API);

class UClass;
class UObject;

namespace UE::CustomRewindExtension
{

	struct CUSTOMREWINDEXTENSIONRUNTIME_API FCustomRewindTrace
	{
		static const TCHAR* const LoggerName;
		static const TCHAR* const ChannelName;

		/** Opens a duration bar on the addressed track. */
		static void BarBegin(const UObject* ContextObject, const FCustomRewindTrackPath& Path, const FCustomRewindPropList& Props);

		/** Closes the duration bar that BarBegin opened on the same path. */
		static void BarEnd(const UObject* ContextObject, const FCustomRewindTrackPath& Path);

		/** Emits a point event (a dot) on the addressed track. */
		static void Event(const UObject* ContextObject, const FCustomRewindTrackPath& Path, const FCustomRewindPropList& Props);

		/** Drops every interned string so the next recording re-emits its own string table. */
		static void ResetStringTable();

		static UObject* GetClassBlueprintObject(const UClass* Class);
	};

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

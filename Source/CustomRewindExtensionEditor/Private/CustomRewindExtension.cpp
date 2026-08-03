//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "CustomRewindExtension.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "CustomRewindExtensionTrace.h"
#include "Trace/Trace.h"

namespace UE::CustomRewindExtension
{

	void FCustomRewindExtension::RecordingStarted()
	{
		UE::Trace::ToggleChannel(FCustomRewindTrace::ChannelName, true);
	}

	void FCustomRewindExtension::RecordingStopped()
	{
		UE::Trace::ToggleChannel(FCustomRewindTrace::ChannelName, false);
	}

	void FCustomRewindExtension::Clear()
	{
		// Runs before a new recording starts: drop the interned strings so the next
		// recording emits its own string table rather than referencing ids that never arrive.
		FCustomRewindTrace::ResetStringTable();
	}

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CoreMinimal.h"
#include "CustomRewindExtensionTrace.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "RewindDebuggerRuntimeInterface/IRewindDebuggerRuntimeExtension.h"

namespace UE::CustomRewindExtension
{

	class FCustomRewindExtension : public IRewindDebuggerRuntimeExtension
	{
	public:
		//~ Begin IRewindDebuggerRuntimeExtension
		virtual void RecordingStarted() override;
		virtual void RecordingStopped() override;
		virtual void Clear() override;
		//~ End IRewindDebuggerRuntimeExtension
	};
} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

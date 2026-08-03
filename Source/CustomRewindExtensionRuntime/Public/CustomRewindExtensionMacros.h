//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CustomRewindExtensionDefines.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "CustomRewindExtensionTrace.h"
#include "CustomRewindPath.h"
#include "CustomRewindProp.h"
#include "CustomRewindReflect.h"

//////////////////////////////////////////////////////////////////////////
// Property capture
//
//	CUSTOM_REWIND_BAR_BEGIN(this, TEXT("Combat/Fireball"),
//		CUSTOM_REWIND_VAL(Charges),                               // label taken from the expression
//		CUSTOM_REWIND_NAMED("Charges Left", Charges - 1),         // explicit label
//		CUSTOM_REWIND_OBJ(TargetActor),                           // clickable object/asset row
//		CUSTOM_REWIND_REFLECT(Ability, TEXT("Cooldown")),         // pulled off the object by reflection
//		CUSTOM_REWIND_STRUCT("Hit", HitResult));                  // every field of a USTRUCT, by reflection

/** Captures an expression, labelling the row with the expression text itself. */
#define CUSTOM_REWIND_VAL(Expr) \
	UE::CustomRewindExtension::FCustomRewindProp(FName(TEXT(#Expr)), (Expr))

/** Captures an expression under an explicit label. Label must be a string literal. */
#define CUSTOM_REWIND_NAMED(Label, Expr) \
	UE::CustomRewindExtension::FCustomRewindProp(FName(TEXT(Label)), (Expr))

/** Captures a UObject as a clickable row. Equivalent to CUSTOM_REWIND_VAL, spelled for intent. */
#define CUSTOM_REWIND_OBJ(Expr) \
	UE::CustomRewindExtension::FCustomRewindProp(FName(TEXT(#Expr)), (Expr))

/** Nests the given rows under a named header row. Groups may contain groups. */
#define CUSTOM_REWIND_GROUP(Label, ...) \
	UE::CustomRewindExtension::MakeGroup(FName(TEXT(Label)), UE::CustomRewindExtension::MakePropList(__VA_ARGS__))

/**
 * Nests each element of a runtime container under a named header row, for lists whose
 * size isn't known at the call site. Elements must be a type CUSTOM_REWIND_VAL accepts.
 */
#define CUSTOM_REWIND_LIST(Label, Range) \
	UE::CustomRewindExtension::MakeList(FName(TEXT(Label)), (Range))

/** Captures named UPROPERTYs off an object by reflection. */
#define CUSTOM_REWIND_REFLECT(Object, ...) \
	UE::CustomRewindExtension::FCustomRewindReflect::Gather((Object), { __VA_ARGS__ })

/**
 * Captures every UPROPERTY of a USTRUCT instance under a named header row, by reflection.
 * Takes the struct by reference, so dereference a pointer at the call site.
 */
#define CUSTOM_REWIND_STRUCT(Label, StructRef) \
	UE::CustomRewindExtension::MakeStruct(FName(TEXT(Label)), (StructRef))

/** Nests each element of a runtime container of USTRUCTs under a named header row. */
#define CUSTOM_REWIND_STRUCT_LIST(Label, Range) \
	UE::CustomRewindExtension::MakeStructList(FName(TEXT(Label)), (Range))

//////////////////////////////////////////////////////////////////////////
// Track addressing
//
// A track is addressed by path depth: segment 1 is the group, segment 2 is the
// track, segments 3 and beyond are sub-tracks. Either pass a "Group/Track" string
// or build the path from mixed segments with CUSTOM_REWIND_PATH.

/** Builds a track path from segments, each a string or a UObject. */
#define CUSTOM_REWIND_PATH(...) \
	UE::CustomRewindExtension::FCustomRewindTrackPath({ __VA_ARGS__ })

//////////////////////////////////////////////////////////////////////////
// Bars and events

/** Opens a duration bar. Property expressions are not evaluated when the channel is off. */
#define CUSTOM_REWIND_BAR_BEGIN(ContextObject, TrackPath, ...) \
	do { \
		if (UE_TRACE_CHANNELEXPR_IS_ENABLED(CustomRewindExtensionChannel)) \
		{ \
			UE::CustomRewindExtension::FCustomRewindTrace::BarBegin( \
				(ContextObject), \
				UE::CustomRewindExtension::FCustomRewindTrackPath(TrackPath), \
				UE::CustomRewindExtension::MakePropList(__VA_ARGS__)); \
		} \
	} while (0)

/** Closes the duration bar opened on the same path. */
#define CUSTOM_REWIND_BAR_END(ContextObject, TrackPath) \
	do { \
		if (UE_TRACE_CHANNELEXPR_IS_ENABLED(CustomRewindExtensionChannel)) \
		{ \
			UE::CustomRewindExtension::FCustomRewindTrace::BarEnd( \
				(ContextObject), \
				UE::CustomRewindExtension::FCustomRewindTrackPath(TrackPath)); \
		} \
	} while (0)

/** Emits a point event (a dot). Property expressions are not evaluated when the channel is off. */
#define CUSTOM_REWIND_EVENT(ContextObject, TrackPath, ...) \
	do { \
		if (UE_TRACE_CHANNELEXPR_IS_ENABLED(CustomRewindExtensionChannel)) \
		{ \
			UE::CustomRewindExtension::FCustomRewindTrace::Event( \
				(ContextObject), \
				UE::CustomRewindExtension::FCustomRewindTrackPath(TrackPath), \
				UE::CustomRewindExtension::MakePropList(__VA_ARGS__)); \
		} \
	} while (0)

#endif // CUSTOM_REWIND_TRACE_ENABLED
	
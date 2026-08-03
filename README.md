# Custom Rewind Debugger Extension

Add your own tracks to Unreal's Rewind Debugger. Record duration bars and point events from C++ macros or Blueprint nodes, with any number of properties per record — structs, containers and object references expand into a searchable details tree.

![Custom Rewind Debugger Extension](Doc/CustomRewindExtension.png)

## Features

- **Duration bars** and **point events** on tracks you address by path, e.g. `"Gameplay Abilities/Fireball"`.
- Any number of properties per record — primitives, `FVector`/`FRotator`/`FTransform`, `UObject*` (clickable, opens the asset), and full `USTRUCT` reflection.
- Containers (arrays, sets, maps) and struct fields expand into a searchable, filterable tree.
- Works from C++ macros or Blueprint nodes — same tracks, same details panel.
- Compiled out of Shipping builds entirely. Blueprint record nodes are `DevelopmentOnly`, so calls are stripped from cooked Shipping builds rather than left as empty calls.

## Installation

1. Copy this folder into your project's `Plugins/CustomRewindExtension`.
2. Enable **Custom Rewind Debugger Extension** in the Plugins window.

## C++ Macros

| Macro | Purpose |
|---|---|
| `CUSTOM_REWIND_BAR_BEGIN(Context, Path, ...)` | Opens a duration bar |
| `CUSTOM_REWIND_BAR_END(Context, Path)` | Closes the bar opened on the same path |
| `CUSTOM_REWIND_EVENT(Context, Path, ...)` | Emits a point event (a dot) |
| `CUSTOM_REWIND_PATH(...)` | Builds a track path from mixed strings and `UObject*` segments |
| `CUSTOM_REWIND_VAL(Expr)` | Captures an expression, labelled with the expression text |
| `CUSTOM_REWIND_NAMED(Label, Expr)` | Captures an expression under an explicit label |
| `CUSTOM_REWIND_OBJ(Expr)` | Captures a `UObject*` as a clickable row |
| `CUSTOM_REWIND_GROUP(Label, ...)` | Nests rows under a named header row |
| `CUSTOM_REWIND_LIST(Label, Range)` | Nests each element of a runtime container under a header row |
| `CUSTOM_REWIND_REFLECT(Object, ...)` | Captures named `UPROPERTY`s off an object by reflection |
| `CUSTOM_REWIND_STRUCT(Label, StructRef)` | Captures every `UPROPERTY` of a `USTRUCT` by reflection |
| `CUSTOM_REWIND_STRUCT_LIST(Label, Range)` | Nests each element of a runtime container of structs |

A track is addressed by path depth — segment 1 is the group, segment 2 is the track, segment 3 and beyond are sub-tracks:

```cpp
CUSTOM_REWIND_BAR_BEGIN(this, TEXT("Combat/Fireball"),
    CUSTOM_REWIND_VAL(Charges),                        // label taken from the expression
    CUSTOM_REWIND_NAMED("Charges Left", Charges - 1),   // explicit label
    CUSTOM_REWIND_OBJ(TargetActor),                     // clickable object/asset row
    CUSTOM_REWIND_REFLECT(Ability, TEXT("Cooldown")),   // pulled off the object by reflection
    CUSTOM_REWIND_STRUCT("Hit", HitResult));             // every field of a USTRUCT, by reflection
```

Add `#include "CustomRewindExtensionMacros.h"` where you use these.

### Example: Ability System Component

Every override below forwards to `Super` unchanged — the macros are the only addition.

```cpp
// MyAbilitySystemComponent.cpp
#include "CustomRewindExtensionMacros.h"

#if CUSTOM_REWIND_TRACE_ENABLED
namespace
{
    /** Rewind tracks hang off the avatar - the pawn you scrub to - and off the owner until there is one. */
    const AActor* GetRewindContext(const UAbilitySystemComponent* AbilitySystem)
    {
        const AActor* Avatar = AbilitySystem->GetAvatarActor_Direct();
        return Avatar ? Avatar : AbilitySystem->GetOwnerActor();
    }

    /** Property rows take no tag container, so tags list as their names. */
    TArray<FName> ToTagNames(const FGameplayTagContainer& Tags)
    {
        TArray<FName> Names;
        Names.Reserve(Tags.Num());

        for (const FGameplayTag& Tag : Tags)
        {
            Names.Add(Tag.GetTagName());
        }

        return Names;
    }

    /** Task bars nest under the ability that owns them; anything else has no bar to nest under. */
    const UGameplayAbility* GetTaskAbility(const UGameplayTask& Task)
    {
        return Cast<UGameplayAbility>(Cast<UObject>(Task.GetTaskOwner()));
    }
}
#endif // CUSTOM_REWIND_TRACE_ENABLED

void UMyAbilitySystemComponent::NotifyAbilityActivated(const FGameplayAbilitySpecHandle Handle, UGameplayAbility* Ability)
{
    Super::NotifyAbilityActivated(Handle, Ability);

#if CUSTOM_REWIND_TRACE_ENABLED
    if (const AActor* Context = GetRewindContext(this))
    {
        CUSTOM_REWIND_BAR_BEGIN(Context, CUSTOM_REWIND_PATH(TEXT("Gameplay Abilities"), Ability),
            CUSTOM_REWIND_OBJ(Ability),
            CUSTOM_REWIND_LIST("Ability Tags", ToTagNames(Ability->GetAssetTags())));
    }
#endif // CUSTOM_REWIND_TRACE_ENABLED
}

void UMyAbilitySystemComponent::NotifyAbilityFailed(const FGameplayAbilitySpecHandle Handle, UGameplayAbility* Ability, const FGameplayTagContainer& FailureReason)
{
    Super::NotifyAbilityFailed(Handle, Ability, FailureReason);

#if CUSTOM_REWIND_TRACE_ENABLED
    if (const AActor* Context = GetRewindContext(this))
    {
        CUSTOM_REWIND_EVENT(Context, TEXT("Gameplay Abilities/Failures"),
            CUSTOM_REWIND_OBJ(Ability),
            CUSTOM_REWIND_LIST("Reason", ToTagNames(FailureReason)));
    }
#endif // CUSTOM_REWIND_TRACE_ENABLED
}

void UMyAbilitySystemComponent::NotifyAbilityEnded(FGameplayAbilitySpecHandle Handle, UGameplayAbility* Ability, bool bWasCancelled)
{
    Super::NotifyAbilityEnded(Handle, Ability, bWasCancelled);

#if CUSTOM_REWIND_TRACE_ENABLED
    if (const AActor* Context = GetRewindContext(this))
    {
        // The outcome goes on a dot at the end; the bar carries what the ability started with.
        CUSTOM_REWIND_EVENT(Context, CUSTOM_REWIND_PATH(TEXT("Gameplay Abilities"), Ability),
            CUSTOM_REWIND_NAMED("Ended", bWasCancelled ? TEXT("Cancelled") : TEXT("Completed")));

        CUSTOM_REWIND_BAR_END(Context, CUSTOM_REWIND_PATH(TEXT("Gameplay Abilities"), Ability));
    }
#endif // CUSTOM_REWIND_TRACE_ENABLED
}

void UMyAbilitySystemComponent::OnTagUpdated(const FGameplayTag& Tag, bool TagExists)
{
    Super::OnTagUpdated(Tag, TagExists);

#if CUSTOM_REWIND_TRACE_ENABLED
    if (const AActor* Context = GetRewindContext(this))
    {
        // The owned set is listed alongside the change, so a dot answers both "what moved"
        // and "what was held at that moment" without scrubbing back through the track.
        CUSTOM_REWIND_EVENT(Context, TEXT("Gameplay Tags"),
            CUSTOM_REWIND_NAMED("Tag", Tag.GetTagName()),
            CUSTOM_REWIND_NAMED("Change", TagExists ? TEXT("Added") : TEXT("Removed")),
            CUSTOM_REWIND_NAMED("Count", GetTagCount(Tag)),
            CUSTOM_REWIND_LIST("Owned Tags", ToTagNames(GetOwnedGameplayTags())));
    }
#endif // CUSTOM_REWIND_TRACE_ENABLED
}

void UMyAbilitySystemComponent::OnGameplayTaskActivated(UGameplayTask& Task)
{
    Super::OnGameplayTaskActivated(Task);

#if CUSTOM_REWIND_TRACE_ENABLED
    if (const UGameplayAbility* TaskAbility = GetTaskAbility(Task))
    {
        if (const AActor* Context = GetRewindContext(this))
        {
            CUSTOM_REWIND_BAR_BEGIN(Context, CUSTOM_REWIND_PATH(TEXT("Gameplay Abilities"), TaskAbility, &Task),
                CUSTOM_REWIND_OBJ(TaskAbility),
                CUSTOM_REWIND_NAMED("Instance Name", Task.GetInstanceName()));
        }
    }
#endif // CUSTOM_REWIND_TRACE_ENABLED
}

void UMyAbilitySystemComponent::OnGameplayTaskDeactivated(UGameplayTask& Task)
{
#if CUSTOM_REWIND_TRACE_ENABLED
    // Closed before Super, which is where the task is released and can lose its owner.
    if (const UGameplayAbility* TaskAbility = GetTaskAbility(Task))
    {
        if (const AActor* Context = GetRewindContext(this))
        {
            CUSTOM_REWIND_BAR_END(Context, CUSTOM_REWIND_PATH(TEXT("Gameplay Abilities"), TaskAbility, &Task));
        }
    }
#endif // CUSTOM_REWIND_TRACE_ENABLED

    Super::OnGameplayTaskDeactivated(Task);
}

int32 UMyAbilitySystemComponent::HandleGameplayEvent(FGameplayTag EventTag, const FGameplayEventData* Payload)
{
#if CUSTOM_REWIND_TRACE_ENABLED
    if (const AActor* Context = GetRewindContext(this))
    {
        if (Payload)
        {
            // Reflected whole, so the rows keep up with FGameplayEventData instead of being listed here.
            CUSTOM_REWIND_EVENT(Context, TEXT("Gameplay Events"),
                CUSTOM_REWIND_NAMED("Event", EventTag.GetTagName()),
                CUSTOM_REWIND_STRUCT("Payload", *Payload));
        }
        else
        {
            CUSTOM_REWIND_EVENT(Context, TEXT("Gameplay Events"),
                CUSTOM_REWIND_NAMED("Event", EventTag.GetTagName()),
                CUSTOM_REWIND_NAMED("Payload", TEXT("None")));
        }
    }
#endif // CUSTOM_REWIND_TRACE_ENABLED

    return Super::HandleGameplayEvent(EventTag, Payload);
}
```

`NotifyAbilityActivated`/`NotifyAbilityFailed`/`NotifyAbilityEnded`, `OnTagUpdated`, `OnGameplayTaskActivated`/`OnGameplayTaskDeactivated` and `HandleGameplayEvent` are all virtuals you already override on `UAbilitySystemComponent` — the macros just go inside them. Everything sits behind `CUSTOM_REWIND_TRACE_ENABLED`: the macros are undefined outside it, so the guard is required, not optional.

### Example: Character Movement Component

Only the movement mode is recorded — one bar per mode, addressed by path, no properties:

```cpp
// MyCharacterMovementComponent.cpp
#include "CustomRewindExtensionMacros.h"

#if CUSTOM_REWIND_TRACE_ENABLED
namespace
{
    /** The enum spells these "MOVE_Walking"; the rewind track reads better as "Walking". */
    FString GetMovementModeName(EMovementMode Mode, uint8 CustomMode)
    {
        if (Mode == MOVE_Custom)
        {
            return FString::Printf(TEXT("Custom %u"), CustomMode);
        }

        FString Name = StaticEnum<EMovementMode>()->GetNameStringByValue(static_cast<int64>(Mode));
        Name.RemoveFromStart(TEXT("MOVE_"));
        return Name;
    }

    /** A track per mode, so each one shows every stretch the character spent in it. */
    FString GetMovementModePath(EMovementMode Mode, uint8 CustomMode)
    {
        return FString::Printf(TEXT("Movement/Mode/%s"), *GetMovementModeName(Mode, CustomMode));
    }
}
#endif // CUSTOM_REWIND_TRACE_ENABLED

void UMyCharacterMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
    Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);

#if CUSTOM_REWIND_TRACE_ENABLED
    // One bar per mode: closing the mode being left, opening the one being entered. Nothing was
    // open before the first change, and closing a path with no open bar does nothing.
    CUSTOM_REWIND_BAR_END(GetOwner(), GetMovementModePath(PreviousMovementMode, PreviousCustomMode));

    CUSTOM_REWIND_BAR_BEGIN(GetOwner(), GetMovementModePath(MovementMode.GetValue(), CustomMovementMode));
#endif // CUSTOM_REWIND_TRACE_ENABLED
}
```

## Blueprint Nodes

All nodes are under the **Custom Rewind Debugger** category.

### Make Rewind Track
Builds a track from a `"Group/Track/Sub"` path string.

![Make Rewind Track](Doc/MakeRewindTrack.png)

### Make Rewind Track (Object)
Builds a track whose leaf segment is named after an object, which also becomes the track's asset link and icon.

![Make Rewind Track (Object)](Doc/MakeRewindTrackWithObject.png)

### Append Rewind Sub Track
Nests a named sub-track under an existing track, to any depth. A named sub-track has no asset or icon of its own, so it drops those of the track above it.

![Append Rewind Sub Track](Doc/AppendRewindSubTrack.png)

### Append Rewind Sub Track (Object)
Nests a sub-track named after an object, which becomes the track's asset link and icon.

![Append Rewind Sub Track (Object)](Doc/AppendRewindSubTrackWithObject.png)

### Rewind Bar Begin
Opens a duration bar on the addressed track. Click **Add pin** to add property rows; each pin's row label follows whatever is connected to it.

![Rewind Bar Begin](Doc/RewindBarBegin.png)

### Rewind Bar End
Closes the duration bar opened on the same track.

![Rewind Bar End](Doc/RewindBarEnd.png)

### Rewind Event
Emits a point event (a dot) on the addressed track, with the same property pins as Rewind Bar Begin.

![Rewind Event](Doc/RewindEvent.png)

All three record nodes default `Context Actor` to `Self` and are stripped from cooked Shipping builds.

## License

[MIT](LICENSE)

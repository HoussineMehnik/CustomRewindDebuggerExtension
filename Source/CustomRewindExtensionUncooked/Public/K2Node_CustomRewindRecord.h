//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "K2Node_AddPinInterface.h"
#include "K2Node_CallFunction.h"

#include "K2Node_CustomRewindRecord.generated.h"

/**
 * Shared behaviour for the record nodes: a variadic run of wildcard property pins that the
 * user adds and removes on the node itself.
 *
 * Each property pin becomes one row in the details panel. Its label is taken from whatever
 * is connected - a variable's name, for instance - which is how the C++ macro labels a row
 * from the expression text.
 */
UCLASS(Abstract)
class UK2Node_CustomRewindRecord : public UK2Node_CallFunction, public IK2Node_AddPinInterface
{
	GENERATED_BODY()

public:

	//~ Begin UEdGraphNode
	virtual void AllocateDefaultPins() override;
	virtual void PostReconstructNode() override;
	virtual void NotifyPinConnectionListChanged(UEdGraphPin* Pin) override;
	virtual void GetNodeContextMenuActions(UToolMenu* Menu, UGraphNodeContextMenuContext* Context) const override;
	virtual FText GetTooltipText() const override;
	//~ End UEdGraphNode

	//~ Begin UK2Node
	virtual void GetMenuActions(FBlueprintActionDatabaseRegistrar& ActionRegistrar) const override;
	virtual FText GetMenuCategory() const override;
	virtual bool IsNodePure() const override { return false; }
	//~ End UK2Node

	//~ Begin IK2Node_AddPinInterface
	virtual void AddInputPin() override;
	virtual bool CanAddPin() const override { return true; }
	//~ End IK2Node_AddPinInterface

	/** True for the wildcard pins this node manages, as opposed to the function's own pins. */
	bool IsPropertyPin(const UEdGraphPin* Pin) const;

	void RemovePropertyPin(UEdGraphPin* Pin);

protected:

	/** Number of wildcard pins to rebuild, persisted so the node keeps its shape. */
	UPROPERTY()
	int32 NumPropertyPins = 1;

	/** Writes the row labels into the hidden pin the runtime reads them from. */
	void UpdatePropertyNames();

	/** Applies the connected pin's type and label, or returns the pin to an unconnected wildcard. */
	void RefreshPropertyPin(UEdGraphPin* Pin);

	static FName GetPropertyPinName(int32 Index);
	static int32 GetPropertyPinIndex(const UEdGraphPin* Pin);
};

/** Opens a duration bar on the addressed track. */
UCLASS()
class UK2Node_CustomRewindBarBegin : public UK2Node_CustomRewindRecord
{
	GENERATED_BODY()

public:
	UK2Node_CustomRewindBarBegin();

	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FSlateIcon GetIconAndTint(FLinearColor& OutColor) const override;
};

/** Emits a point event on the addressed track. */
UCLASS()
class UK2Node_CustomRewindEvent : public UK2Node_CustomRewindRecord
{
	GENERATED_BODY()

public:
	UK2Node_CustomRewindEvent();

	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FSlateIcon GetIconAndTint(FLinearColor& OutColor) const override;
};

/**
 * Closes the duration bar opened on the same track.
 *
 * Has no property pins, so it is a plain function call rather than a UK2Node_CustomRewindRecord;
 * it exists only to give the node its own icon in place of the generic function call one.
 */
UCLASS()
class UK2Node_CustomRewindBarEnd : public UK2Node_CallFunction
{
	GENERATED_BODY()

public:
	UK2Node_CustomRewindBarEnd();

	//~ Begin UEdGraphNode
	virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
	virtual FSlateIcon GetIconAndTint(FLinearColor& OutColor) const override;
	//~ End UEdGraphNode

	//~ Begin UK2Node
	virtual void GetMenuActions(FBlueprintActionDatabaseRegistrar& ActionRegistrar) const override;
	virtual FText GetMenuCategory() const override;
	//~ End UK2Node
};

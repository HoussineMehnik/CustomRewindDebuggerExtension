//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "K2Node_CustomRewindRecord.h"

#include "BlueprintActionDatabaseRegistrar.h"
#include "BlueprintNodeSpawner.h"
#include "CustomRewindLibrary.h"
#include "EdGraphSchema_K2.h"
#include "KismetCompiler.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "ScopedTransaction.h"
#include "Styling/AppStyle.h"
#include "ToolMenu.h"
#include "ToolMenuSection.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(K2Node_CustomRewindRecord)

#define LOCTEXT_NAMESPACE "K2Node_CustomRewindRecord"

namespace UE::CustomRewindExtension::NodePrivate
{
	const FName PropertyNamesPinName("PropertyNames");
}

FName UK2Node_CustomRewindRecord::GetPropertyPinName(int32 Index)
{
	return FName(*FString::Printf(TEXT("Property_%d"), Index));
}

int32 UK2Node_CustomRewindRecord::GetPropertyPinIndex(const UEdGraphPin* Pin)
{
	int32 Index = INDEX_NONE;
	LexFromString(Index, *Pin->PinName.ToString().RightChop(FCString::Strlen(TEXT("Property_"))));
	return Index;
}

bool UK2Node_CustomRewindRecord::IsPropertyPin(const UEdGraphPin* Pin) const
{
	return Pin && Pin->Direction == EGPD_Input && Pin->PinName.ToString().StartsWith(TEXT("Property_"));
}

void UK2Node_CustomRewindRecord::AllocateDefaultPins()
{
	Super::AllocateDefaultPins();

	for (int32 Index = 0; Index < NumPropertyPins; ++Index)
	{
		UEdGraphPin* Pin = CreatePin(EGPD_Input, UEdGraphSchema_K2::PC_Wildcard, GetPropertyPinName(Index));
		Pin->PinFriendlyName = FText::Format(LOCTEXT("PropertyPin", "Property {0}"), FText::AsNumber(Index));
	}
}

void UK2Node_CustomRewindRecord::PostReconstructNode()
{
	Super::PostReconstructNode();

	// Reconstruction rebuilds the pins as wildcards and restores their links, but nothing
	// re-derives the type from those links, so do it here or a refreshed node loses its types.
	for (UEdGraphPin* Pin : Pins)
	{
		if (IsPropertyPin(Pin))
		{
			RefreshPropertyPin(Pin);
		}
	}

	UpdatePropertyNames();
}

void UK2Node_CustomRewindRecord::NotifyPinConnectionListChanged(UEdGraphPin* Pin)
{
	Super::NotifyPinConnectionListChanged(Pin);

	if (!IsPropertyPin(Pin))
	{
		return;
	}

	RefreshPropertyPin(Pin);
	UpdatePropertyNames();
}

void UK2Node_CustomRewindRecord::RefreshPropertyPin(UEdGraphPin* Pin)
{
	// A connected wildcard takes the type of whatever drives it, and its label follows the
	// same source, so a plugged-in variable names its own row.
	if (Pin->LinkedTo.Num() > 0 && Pin->LinkedTo[0])
	{
		const UEdGraphPin* Source = Pin->LinkedTo[0];
		Pin->PinType = Source->PinType;
		Pin->PinFriendlyName = Source->PinFriendlyName.IsEmpty()
			? FText::FromName(Source->PinName)
			: Source->PinFriendlyName;
	}
	else
	{
		Pin->PinType.ResetToDefaults();
		Pin->PinType.PinCategory = UEdGraphSchema_K2::PC_Wildcard;
		Pin->PinFriendlyName = FText::Format(LOCTEXT("PropertyPin", "Property {0}"), FText::AsNumber(GetPropertyPinIndex(Pin)));
	}
}

void UK2Node_CustomRewindRecord::UpdatePropertyNames()
{
	UEdGraphPin* NamesPin = FindPin(UE::CustomRewindExtension::NodePrivate::PropertyNamesPinName, EGPD_Input);
	if (!NamesPin)
	{
		return;
	}

	TArray<FString> Labels;
	for (UEdGraphPin* Pin : Pins)
	{
		if (!IsPropertyPin(Pin))
		{
			continue;
		}

		Labels.Add(Pin->PinFriendlyName.IsEmpty() ? Pin->PinName.ToString() : Pin->PinFriendlyName.ToString());
	}

	NamesPin->DefaultValue = FString::Join(Labels, UCustomRewindLibrary::GetPropertyNameDelimiter());
}

void UK2Node_CustomRewindRecord::AddInputPin()
{
	const FScopedTransaction Transaction(LOCTEXT("AddPropertyPin", "Add Property Pin"));
	Modify();

	++NumPropertyPins;

	UEdGraphPin* Pin = CreatePin(EGPD_Input, UEdGraphSchema_K2::PC_Wildcard, GetPropertyPinName(NumPropertyPins - 1));
	Pin->PinFriendlyName = FText::Format(LOCTEXT("PropertyPin", "Property {0}"), FText::AsNumber(NumPropertyPins - 1));

	UpdatePropertyNames();

	GetGraph()->NotifyGraphChanged();
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GetBlueprint());
}

void UK2Node_CustomRewindRecord::RemovePropertyPin(UEdGraphPin* Pin)
{
	if (!IsPropertyPin(Pin))
	{
		return;
	}

	const FScopedTransaction Transaction(LOCTEXT("RemovePropertyPin", "Remove Property Pin"));
	Modify();

	Pin->MarkAsGarbage();
	Pins.Remove(Pin);
	--NumPropertyPins;

	// Rebuilt so the remaining pins close the gap in their numbering.
	ReconstructNode();

	GetGraph()->NotifyGraphChanged();
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GetBlueprint());
}

void UK2Node_CustomRewindRecord::GetNodeContextMenuActions(UToolMenu* Menu, UGraphNodeContextMenuContext* Context) const
{
	Super::GetNodeContextMenuActions(Menu, Context);

	if (!Context || !Context->Pin || !IsPropertyPin(Context->Pin) || NumPropertyPins <= 1)
	{
		return;
	}

	UK2Node_CustomRewindRecord* MutableThis = const_cast<UK2Node_CustomRewindRecord*>(this);
	UEdGraphPin* TargetPin = const_cast<UEdGraphPin*>(Context->Pin);

	FToolMenuSection& Section = Menu->AddSection("CustomRewindRecord", LOCTEXT("SectionName", "Custom Rewind"));
	Section.AddMenuEntry(
		"RemovePropertyPin",
		LOCTEXT("RemovePin", "Remove Property Pin"),
		LOCTEXT("RemovePinTooltip", "Removes this property row from the record."),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateLambda([MutableThis, TargetPin]() { MutableThis->RemovePropertyPin(TargetPin); })));
}

void UK2Node_CustomRewindRecord::GetMenuActions(FBlueprintActionDatabaseRegistrar& ActionRegistrar) const
{
	UClass* ActionKey = GetClass();
	if (ActionKey->HasAnyClassFlags(CLASS_Abstract) || !ActionRegistrar.IsOpenForRegistration(ActionKey))
	{
		return;
	}

	UBlueprintNodeSpawner* Spawner = UBlueprintNodeSpawner::Create(ActionKey);
	check(Spawner);
	ActionRegistrar.AddBlueprintAction(ActionKey, Spawner);
}

FText UK2Node_CustomRewindRecord::GetMenuCategory() const
{
	return LOCTEXT("MenuCategory", "Custom Rewind Debugger");
}

FText UK2Node_CustomRewindRecord::GetTooltipText() const
{
	return LOCTEXT("NodeTooltip",
		"Records to a Rewind Debugger track.\n\n"
		"Track Path addresses the track as \"Group/Track/Sub\". Each property pin becomes a row "
		"in the details panel, labelled after whatever is connected to it.");
}


UK2Node_CustomRewindBarBegin::UK2Node_CustomRewindBarBegin()
{
	FunctionReference.SetExternalMember(
		GET_FUNCTION_NAME_CHECKED(UCustomRewindLibrary, RewindBarBegin), UCustomRewindLibrary::StaticClass());
}

FText UK2Node_CustomRewindBarBegin::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return LOCTEXT("BarBeginTitle", "Rewind Bar Begin");
}

FSlateIcon UK2Node_CustomRewindBarBegin::GetIconAndTint(FLinearColor& OutColor) const
{
	OutColor = FLinearColor(0.4f, 0.9f, 0.4f);
	return FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Play");
}


UK2Node_CustomRewindEvent::UK2Node_CustomRewindEvent()
{
	FunctionReference.SetExternalMember(
		GET_FUNCTION_NAME_CHECKED(UCustomRewindLibrary, RewindEvent), UCustomRewindLibrary::StaticClass());
}

FText UK2Node_CustomRewindEvent::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return LOCTEXT("EventTitle", "Rewind Event");
}

FSlateIcon UK2Node_CustomRewindEvent::GetIconAndTint(FLinearColor& OutColor) const
{
	OutColor = FLinearColor(0.95f, 0.8f, 0.3f);
	return FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Event");
}


UK2Node_CustomRewindBarEnd::UK2Node_CustomRewindBarEnd()
{
	FunctionReference.SetExternalMember(
		GET_FUNCTION_NAME_CHECKED(UCustomRewindLibrary, RewindBarEnd), UCustomRewindLibrary::StaticClass());
}

FText UK2Node_CustomRewindBarEnd::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
	return LOCTEXT("BarEndTitle", "Rewind Bar End");
}

FSlateIcon UK2Node_CustomRewindBarEnd::GetIconAndTint(FLinearColor& OutColor) const
{
	OutColor = FLinearColor(0.9f, 0.4f, 0.4f);
	return FSlateIcon(FAppStyle::GetAppStyleSetName(), "GenericStop");
}

void UK2Node_CustomRewindBarEnd::GetMenuActions(FBlueprintActionDatabaseRegistrar& ActionRegistrar) const
{
	UClass* ActionKey = GetClass();
	if (!ActionRegistrar.IsOpenForRegistration(ActionKey))
	{
		return;
	}

	UBlueprintNodeSpawner* Spawner = UBlueprintNodeSpawner::Create(ActionKey);
	check(Spawner);
	ActionRegistrar.AddBlueprintAction(ActionKey, Spawner);
}

FText UK2Node_CustomRewindBarEnd::GetMenuCategory() const
{
	return LOCTEXT("MenuCategory", "Custom Rewind Debugger");
}

#undef LOCTEXT_NAMESPACE

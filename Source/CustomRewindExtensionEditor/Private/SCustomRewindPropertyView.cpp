//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#include "SCustomRewindPropertyView.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "CustomTraceProvider.h"
#include "Editor.h"
#include "Framework/Commands/GenericCommands.h"
#include "Framework/Commands/UICommandList.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/TextFilterExpressionEvaluator.h"
#include "Styling/AppStyle.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SScrollBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SExpanderArrow.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "SCustomRewindPropertyView"

namespace UE::CustomRewindExtension
{
	namespace RewindPropColumns
	{
		const FName Name("Name");
		const FName Value("Value");
	}

	FText FormatCustomRewindPropValue(const FCustomRewindPropValue& InProp)
	{
		switch (InProp.Type)
		{
		case ECustomRewindPropType::Header:
			// Grouping rows are usually valueless, but containers describe their size here.
			return FText::FromString(InProp.Value);

		case ECustomRewindPropType::Bool:
			return InProp.Numeric != 0.0 ? LOCTEXT("True", "true") : LOCTEXT("False", "false");

		case ECustomRewindPropType::Int:
			return FText::AsNumber(static_cast<int64>(InProp.Numeric));

		case ECustomRewindPropType::Double:
			return FText::FromString(FString::SanitizeFloat(InProp.Numeric));

		case ECustomRewindPropType::Object:
		case ECustomRewindPropType::String:
		default:
			return FText::FromString(InProp.Value);
		}
	}

	void OpenCustomRewindAsset(const FString& InAssetPath)
	{
		if (InAssetPath.IsEmpty())
		{
			return;
		}

		UObject* Asset = FindObject<UObject>(nullptr, *InAssetPath);
		if (!Asset)
		{
			Asset = LoadObject<UObject>(nullptr, *InAssetPath);
		}
		if (!Asset)
		{
			return;
		}

		if (UAssetEditorSubsystem* AssetEditorSubsystem = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>())
		{
			AssetEditorSubsystem->OpenEditorForAsset(Asset);
		}
	}

	namespace
	{
		/** Matches a single string against the active filter expression. */
		class FCustomRewindPropFilterContext : public ITextFilterExpressionContext
		{
		public:
			explicit FCustomRewindPropFilterContext(const FString& InString)
				: String(InString)
			{
			}

			virtual bool TestBasicStringExpression(const FTextFilterString& InValue, const ETextFilterTextComparisonMode InTextComparisonMode) const override
			{
				return TextFilterUtils::TestBasicStringExpression(String, InValue, InTextComparisonMode);
			}

			virtual bool TestComplexExpression(const FName& InKey, const FTextFilterString& InValue, const ETextFilterComparisonOperation InComparisonOperation, const ETextFilterTextComparisonMode InTextComparisonMode) const override
			{
				return false;
			}

		private:
			const FString& String;
		};

		/** One name/value row. */
		class SCustomRewindPropRow : public SMultiColumnTableRow<TSharedRef<FCustomRewindPropNode>>
		{
		public:
			SLATE_BEGIN_ARGS(SCustomRewindPropRow) {}
				SLATE_ATTRIBUTE(FText, HighlightText)
			SLATE_END_ARGS()

			void Construct(const FArguments& InArgs, const TSharedRef<STableViewBase>& InOwnerTable, const TSharedRef<FCustomRewindPropNode>& InNode)
			{
				Node = InNode;
				HighlightText = InArgs._HighlightText;

				SMultiColumnTableRow<TSharedRef<FCustomRewindPropNode>>::Construct(FSuperRowType::FArguments(), InOwnerTable);
			}

			virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& InColumnName) override
			{
				if (InColumnName == RewindPropColumns::Name)
				{
					return SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SExpanderArrow, SharedThis(this))
						]
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(2.0f, 0.0f)
						[
							SNew(STextBlock)
							.Text(Node->Name)
							.ToolTipText(Node->TypeName)
							.HighlightText(HighlightText)
						];
				}

				if (InColumnName == RewindPropColumns::Value)
				{
					// Object rows link through to their asset; everything else is plain text.
					if (!Node->AssetPath.IsEmpty())
					{
						const FString AssetPath = Node->AssetPath;

						return SNew(SButton)
							.ButtonStyle(FAppStyle::Get(), "HoverHintOnly")
							.ContentPadding(FMargin(2.0f, 0.0f))
							.ToolTipText(FText::FromString(AssetPath))
							.OnClicked_Lambda([AssetPath]()
								{
									OpenCustomRewindAsset(AssetPath);
									return FReply::Handled();
								})
							[
								SNew(STextBlock)
								.Text(Node->Value)
								.HighlightText(HighlightText)
								.ColorAndOpacity(FLinearColor(0.35f, 0.65f, 1.0f))
							];
					}

					return SNew(STextBlock)
						.Text(Node->Value)
						.ToolTipText(Node->TypeName)
						.HighlightText(HighlightText)
						.Margin(FMargin(2.0f, 0.0f));
				}

				return SNullWidget::NullWidget;
			}

		private:
			TSharedPtr<FCustomRewindPropNode> Node;
			TAttribute<FText> HighlightText;
		};

	} // namespace


	FString FCustomRewindPropNode::GetSearchText() const
	{
		return Name.ToString() + TEXT(" ") + Value.ToString();
	}



	TArray<TSharedRef<FCustomRewindPropNode>> BuildPropNodes(TArrayView<const FCustomRewindPropValue> InProps, uint32 InIdSeed)
	{
		TArray<TSharedRef<FCustomRewindPropNode>> Roots;

		const int32 Count = InProps.Num();
		if (Count == 0)
		{
			return Roots;
		}

		TArray<TSharedPtr<FCustomRewindPropNode>> Built;
		Built.SetNum(Count);

		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FCustomRewindPropValue& Prop = InProps[Index];

			TSharedRef<FCustomRewindPropNode> Node = MakeShared<FCustomRewindPropNode>();
			Node->Name = FText::FromString(Prop.Name);
			Node->Value = FormatCustomRewindPropValue(Prop);
			Node->TypeName = FText::FromString(Prop.TypeName);

			if (Prop.Type == ECustomRewindPropType::Object)
			{
				Node->AssetPath = Prop.AssetPath;
			}

			Built[Index] = Node;
		}

		// Second pass, so a child can reference a parent that appears later in the array.
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const FCustomRewindPropValue& Prop = InProps[Index];
			const TSharedRef<FCustomRewindPropNode> Node = Built[Index].ToSharedRef();

			// Producers only ever point at an earlier row; enforcing that here means a
			// malformed trace can't build a cycle and hang the tree walks below.
			const bool bHasParent = Prop.ParentIndex >= 0 && Prop.ParentIndex < Index;

			if (bHasParent)
			{
				const TSharedRef<FCustomRewindPropNode> Parent = Built[Prop.ParentIndex].ToSharedRef();
				// Ids are derived from the parent chain so identical names under different
				// parents keep independent expansion state.
				Node->Id = HashCombine(Parent->Id, GetTypeHash(Prop.Name));
				Parent->AddChild(Node);
			}
			else
			{
				Node->Id = HashCombine(InIdSeed, GetTypeHash(Prop.Name));
				Roots.Add(Node);
			}
		}

		return Roots;
	}


	void SCustomRewindPropertyView::Construct(const FArguments& InArgs)
	{
		EmptyText = InArgs._EmptyText.IsEmpty()
			? LOCTEXT("NoProperties", "No recorded properties at this time.")
			: InArgs._EmptyText;

		TextFilter = MakeShared<FTextFilterExpressionEvaluator>(ETextFilterExpressionEvaluatorMode::BasicString);

		CommandList = MakeShared<FUICommandList>();
		CommandList->MapAction(FGenericCommands::Get().Copy,
			FExecuteAction::CreateSP(this, &SCustomRewindPropertyView::HandleCopy),
			FCanExecuteAction::CreateSP(this, &SCustomRewindPropertyView::CanCopy));

		TreeView = SNew(STreeView<TSharedRef<FCustomRewindPropNode>>)
			.SelectionMode(ESelectionMode::Multi)
			.OnGenerateRow(this, &SCustomRewindPropertyView::HandleGenerateRow)
			.OnGetChildren(this, &SCustomRewindPropertyView::HandleGetChildren)
			.OnExpansionChanged(this, &SCustomRewindPropertyView::HandleExpansionChanged)
			.TreeItemsSource(&FilteredNodes)
			.Visibility(this, &SCustomRewindPropertyView::GetTreeVisibility)
			.HeaderRow(
				SNew(SHeaderRow)
				.Visibility(EVisibility::Collapsed)
				+ SHeaderRow::Column(RewindPropColumns::Name)
				.DefaultLabel(LOCTEXT("NameColumn", "Name"))
				+ SHeaderRow::Column(RewindPropColumns::Value)
				.DefaultLabel(LOCTEXT("ValueColumn", "Value"))
			);

		ChildSlot
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SSearchBox)
				.HintText(LOCTEXT("SearchHint", "Search"))
				.OnTextChanged_Lambda([this](const FText& InText)
					{
						FilterText = InText;
						RefreshFilter();
					})
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(8.0f, 6.0f)
			[
				SNew(STextBlock)
				.Text_Lambda([this]()
					{
						// Distinguish "nothing recorded here" from "the search excluded everything".
						return FilterText.IsEmpty() ? EmptyText : LOCTEXT("NoMatches", "No properties match the search.");
					})
				.ColorAndOpacity(FLinearColor(0.6f, 0.6f, 0.6f))
				.Visibility(this, &SCustomRewindPropertyView::GetEmptyTextVisibility)
			]
			+ SVerticalBox::Slot().FillHeight(1.0f)
			[
				SNew(SScrollBorder, TreeView.ToSharedRef())
				[
					TreeView.ToSharedRef()
				]
			]
		];
	}

	EVisibility SCustomRewindPropertyView::GetTreeVisibility() const
	{
		return FilteredNodes.Num() > 0 ? EVisibility::Visible : EVisibility::Collapsed;
	}

	EVisibility SCustomRewindPropertyView::GetEmptyTextVisibility() const
	{
		return FilteredNodes.Num() > 0 ? EVisibility::Collapsed : EVisibility::Visible;
	}

	void SCustomRewindPropertyView::SetNodes(TArray<TSharedRef<FCustomRewindPropNode>> InNodes)
	{
		RootNodes = MoveTemp(InNodes);

		for (const TSharedRef<FCustomRewindPropNode>& Node : RootNodes)
		{
			RefreshExpansionRecursive(Node);
		}

		RefreshFilter();
	}

	TSharedRef<ITableRow> SCustomRewindPropertyView::HandleGenerateRow(TSharedRef<FCustomRewindPropNode> InItem, const TSharedRef<STableViewBase>& OwnerTable)
	{
		return SNew(SCustomRewindPropRow, OwnerTable, InItem)
			.HighlightText(MakeAttributeLambda([this]() { return FilterText; }));
	}

	void SCustomRewindPropertyView::HandleGetChildren(TSharedRef<FCustomRewindPropNode> InItem, TArray<TSharedRef<FCustomRewindPropNode>>& OutChildren)
	{
		for (const TSharedRef<FCustomRewindPropNode>& Child : InItem->Children)
		{
			if (Child->FilterState != ECustomRewindNodeFilterState::Hidden)
			{
				OutChildren.Add(Child);
			}
		}
	}

	void SCustomRewindPropertyView::HandleExpansionChanged(TSharedRef<FCustomRewindPropNode> InItem, bool bInExpanded)
	{
		if (!bRecordExpansion || InItem->Id == 0)
		{
			return;
		}

		if (bInExpanded)
		{
			ExpandedIds.Add(InItem->Id);
		}
		else
		{
			ExpandedIds.Remove(InItem->Id);
		}
	}

	void SCustomRewindPropertyView::RefreshExpansionRecursive(const TSharedRef<FCustomRewindPropNode>& InNode)
	{
		for (const TSharedRef<FCustomRewindPropNode>& Child : InNode->Children)
		{
			TreeView->SetItemExpansion(Child, ExpandedIds.Contains(Child->Id));
			RefreshExpansionRecursive(Child);
		}
	}

	ECustomRewindNodeFilterState SCustomRewindPropertyView::RefreshFilterRecursive(const TSharedRef<FCustomRewindPropNode>& InNode)
	{
		InNode->FilterState = ECustomRewindNodeFilterState::Hidden;

		// A matching descendant keeps its whole ancestor chain visible.
		for (const TSharedRef<FCustomRewindPropNode>& Child : InNode->Children)
		{
			const ECustomRewindNodeFilterState ChildState = RefreshFilterRecursive(Child);
			InNode->FilterState = static_cast<ECustomRewindNodeFilterState>(
				FMath::Max(static_cast<uint8>(ChildState), static_cast<uint8>(InNode->FilterState)));
		}

		if (InNode->FilterState == ECustomRewindNodeFilterState::Hidden)
		{
			if (FilterText.IsEmpty())
			{
				InNode->FilterState = ECustomRewindNodeFilterState::Visible;
			}
			else if (TextFilter->TestTextFilter(FCustomRewindPropFilterContext(InNode->GetSearchText())))
			{
				InNode->FilterState = ECustomRewindNodeFilterState::Highlighted;
			}
		}

		{
			// Auto-expansion while filtering is transient and must not overwrite saved state.
			TGuardValue<bool> Guard(bRecordExpansion, false);
			const bool bAutoExpand = !FilterText.IsEmpty() && InNode->FilterState == ECustomRewindNodeFilterState::Highlighted;
			TreeView->SetItemExpansion(InNode, bAutoExpand);
		}

		return InNode->FilterState;
	}

	void SCustomRewindPropertyView::RefreshFilter()
	{
		FilteredNodes.Reset();
		TextFilter->SetFilterText(FilterText);

		for (const TSharedRef<FCustomRewindPropNode>& Node : RootNodes)
		{
			if (RefreshFilterRecursive(Node) != ECustomRewindNodeFilterState::Hidden)
			{
				FilteredNodes.Add(Node);
			}

			TreeView->SetItemExpansion(Node, true);
		}

		if (FilterText.IsEmpty())
		{
			for (const TSharedRef<FCustomRewindPropNode>& Node : RootNodes)
			{
				RefreshExpansionRecursive(Node);
			}
		}

		TreeView->RequestTreeRefresh();
	}

	FReply SCustomRewindPropertyView::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
	{
		if (CommandList->ProcessCommandBindings(InKeyEvent))
		{
			return FReply::Handled();
		}

		return FReply::Unhandled();
	}

	bool SCustomRewindPropertyView::CanCopy() const
	{
		return TreeView.IsValid() && TreeView->GetNumItemsSelected() > 0;
	}

	void SCustomRewindPropertyView::CopyRecursive(const TSharedRef<FCustomRewindPropNode>& InNode, FString& InOutText) const
	{
		if (InNode->FilterState != ECustomRewindNodeFilterState::Hidden && TreeView->IsItemSelected(InNode))
		{
			InOutText += FString::Printf(TEXT("%s\t%s\r\n"), *InNode->Name.ToString(), *InNode->Value.ToString());
		}

		for (const TSharedRef<FCustomRewindPropNode>& Child : InNode->Children)
		{
			CopyRecursive(Child, InOutText);
		}
	}

	void SCustomRewindPropertyView::HandleCopy()
	{
		FString Text;

		for (const TSharedRef<FCustomRewindPropNode>& Node : RootNodes)
		{
			CopyRecursive(Node, Text);
		}

		if (!Text.IsEmpty())
		{
			FPlatformApplicationMisc::ClipboardCopy(*Text);
		}
	}

} // namespace UE::CustomRewindExtension

#undef LOCTEXT_NAMESPACE

#endif // CUSTOM_REWIND_TRACE_ENABLED

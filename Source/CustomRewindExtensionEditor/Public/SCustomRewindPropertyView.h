//================= Custom Rewind Extension Plugin =======================//
// Copyright Elhoussine Mehnik (ue4resources@gmail.com). All Rights Reserved.
//================== http://unrealengineresources.com/ =====================//

#pragma once

#include "CoreMinimal.h"
#include "CustomRewindExtensionTrace.h"

#if CUSTOM_REWIND_TRACE_ENABLED

#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/STreeView.h"

class FTextFilterExpressionEvaluator;
class FUICommandList;

namespace UE::CustomRewindExtension
{
	struct FCustomRewindPropValue;

	/** Ordered so FMath::Max propagates the strongest state from children up to their parent. */
	enum class ECustomRewindNodeFilterState : uint8
	{
		Hidden = 0,
		Visible = 1,
		Highlighted = 2,
	};

	/** One row of the details tree. */
	struct FCustomRewindPropNode : TSharedFromThis<FCustomRewindPropNode>
	{
		FText Name;
		FText Value;
		FText TypeName;

		/** Non-empty on object rows; makes the value clickable and opens the asset. */
		FString AssetPath;

		/** Stable across scrubbing, so expansion state survives a refresh. */
		uint32 Id = 0;

		TArray<TSharedRef<FCustomRewindPropNode>> Children;
		ECustomRewindNodeFilterState FilterState = ECustomRewindNodeFilterState::Visible;

		const TSharedRef<FCustomRewindPropNode>& AddChild(const TSharedRef<FCustomRewindPropNode>& InChild)
		{
			return Children.Add_GetRef(InChild);
		}

		/** Name and value joined, which is what the search box matches against. */
		FString GetSearchText() const;
	};

	/** Renders a recorded value the way the details rows show it. */
	FText FormatCustomRewindPropValue(const FCustomRewindPropValue& InProp);

	/** Opens the asset a recorded path points at, loading it if it isn't in memory. Does nothing if it can't be found. */
	void OpenCustomRewindAsset(const FString& InAssetPath);

	/**
	 * Builds a node tree out of flat recorded rows, honouring their ParentIndex links.
	 * InIdSeed salts the expansion ids, so several sibling trees built from identically
	 * named rows don't end up sharing expansion state.
	 */
	TArray<TSharedRef<FCustomRewindPropNode>> BuildPropNodes(TArrayView<const FCustomRewindPropValue> InProps, uint32 InIdSeed = 0);

	/**
	 * Searchable, expandable name/value tree for recorded properties.
	 * Presentation only - callers push rows in with SetNodes.
	 */
	class SCustomRewindPropertyView : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SCustomRewindPropertyView) {}
			/** Shown in place of the tree while there is nothing to display. */
			SLATE_ARGUMENT(FText, EmptyText)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs);

		/** Replaces the displayed rows, keeping expansion and the active search. */
		void SetNodes(TArray<TSharedRef<FCustomRewindPropNode>> InNodes);

	private:
		//~ Begin SWidget
		virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
		//~ End SWidget

		TSharedRef<ITableRow> HandleGenerateRow(TSharedRef<FCustomRewindPropNode> InItem, const TSharedRef<STableViewBase>& OwnerTable);
		void HandleGetChildren(TSharedRef<FCustomRewindPropNode> InItem, TArray<TSharedRef<FCustomRewindPropNode>>& OutChildren);
		void HandleExpansionChanged(TSharedRef<FCustomRewindPropNode> InItem, bool bInExpanded);

		void RefreshFilter();
		ECustomRewindNodeFilterState RefreshFilterRecursive(const TSharedRef<FCustomRewindPropNode>& InNode);
		void RefreshExpansionRecursive(const TSharedRef<FCustomRewindPropNode>& InNode);

		void HandleCopy();
		bool CanCopy() const;
		void CopyRecursive(const TSharedRef<FCustomRewindPropNode>& InNode, FString& InOutText) const;

		EVisibility GetTreeVisibility() const;
		EVisibility GetEmptyTextVisibility() const;

		TSharedPtr<STreeView<TSharedRef<FCustomRewindPropNode>>> TreeView;
		TArray<TSharedRef<FCustomRewindPropNode>> RootNodes;
		TArray<TSharedRef<FCustomRewindPropNode>> FilteredNodes;

		TSharedPtr<FTextFilterExpressionEvaluator> TextFilter;
		TSharedPtr<FUICommandList> CommandList;

		TSet<uint32> ExpandedIds;
		FText FilterText;
		FText EmptyText;

		/** Cleared while the filter drives expansion, so auto-expand doesn't overwrite the user's choices. */
		bool bRecordExpansion = true;
	};

} // namespace UE::CustomRewindExtension

#endif // CUSTOM_REWIND_TRACE_ENABLED

#include "UI/DialogSideNavWidget.h"

#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/DialogSideTabWidget.h"
#include "UObject/SoftObjectPath.h"

void UDialogSideNavWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	if (!IsDesignTime())
	{
		return;
	}

	const TArray<FDialogSideTabData> PreviewTabs = {
		{TEXT("Faction"), FText::FromString(TEXT("门派")), true},
		{TEXT("Command"), FText::FromString(TEXT("指令")), false},
	};
	SetTabs(PreviewTabs, TEXT("Faction"));
}

void UDialogSideNavWidget::SetTabs(
	const TArray<FDialogSideTabData>& InTabs,
	const FName InActiveTabId)
{
	Tabs = InTabs;
	ActiveTabId = InActiveTabId;
	TabWidgets.Reset();
	if (!TabListBox)
	{
		return;
	}

	TabListBox->ClearChildren();
	const TSubclassOf<UDialogSideTabWidget> ResolvedClass = ResolveTabItemClass();
	if (!ResolvedClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Missing WBP_DialogSideTabItem"));
		return;
	}

	for (const FDialogSideTabData& Tab : Tabs)
	{
		UDialogSideTabWidget* Item = CreateWidget<UDialogSideTabWidget>(
			this, ResolvedClass);
		if (!Item)
		{
			continue;
		}
		Item->SetTabData(
			Tab.TabId, Tab.Label, Tab.bEnabled, Tab.TabId == ActiveTabId);
		Item->OnTabClicked.AddUniqueDynamic(
			this, &UDialogSideNavWidget::HandleTabClicked);
		if (UVerticalBoxSlot* ItemSlot = TabListBox->AddChildToVerticalBox(Item))
		{
			ItemSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 2.0f));
			ItemSlot->SetHorizontalAlignment(HAlign_Fill);
		}
		TabWidgets.Add(Item);
	}
}

void UDialogSideNavWidget::HandleTabClicked(const FName TabId)
{
	const FDialogSideTabData* Tab = Tabs.FindByPredicate(
		[TabId](const FDialogSideTabData& Candidate)
		{
			return Candidate.TabId == TabId;
		});
	if (!Tab || !Tab->bEnabled)
	{
		return;
	}

	ActiveTabId = TabId;
	for (int32 Index = 0; Index < TabWidgets.Num() && Index < Tabs.Num(); ++Index)
	{
		if (TabWidgets[Index])
		{
			TabWidgets[Index]->SetSelected(Tabs[Index].TabId == ActiveTabId);
		}
	}
	OnSelectionChanged.Broadcast(TabId);
}

TSubclassOf<UDialogSideTabWidget> UDialogSideNavWidget::ResolveTabItemClass() const
{
	if (TabItemClass)
	{
		return TabItemClass;
	}
	static const FSoftClassPath ClassPath(
		TEXT("/Game/GameClient/UI/Skills/Widgets/"
			"WBP_DialogSideTabItem.WBP_DialogSideTabItem_C"));
	return Cast<UClass>(ClassPath.TryLoad());
}

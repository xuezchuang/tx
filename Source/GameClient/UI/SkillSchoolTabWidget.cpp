#include "UI/SkillSchoolTabWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "UI/SkillIconSlotWidget.h"

void USkillSchoolTabWidget::SetCategoryData(
	const int32 InCategoryIndex,
	const FText& InLabel,
	UTexture2D* InIconTexture,
	const bool bInSelected)
{
	CategoryIndex = InCategoryIndex;
	Label = InLabel;
	IconTexture = InIconTexture;
	bSelected = bInSelected;
	RefreshState();
}

void USkillSchoolTabWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (TabButton)
	{
		TabButton->OnClicked.AddUniqueDynamic(this, &USkillSchoolTabWidget::HandleClicked);
		TabButton->OnHovered.AddUniqueDynamic(this, &USkillSchoolTabWidget::HandleHovered);
		TabButton->OnUnhovered.AddUniqueDynamic(this, &USkillSchoolTabWidget::HandleUnhovered);
	}
}

void USkillSchoolTabWidget::HandleClicked()
{
	if (CategoryIndex != INDEX_NONE)
	{
		OnSchoolSelected.Broadcast(CategoryIndex);
	}
}

void USkillSchoolTabWidget::HandleHovered()
{
	bHovered = true;
	RefreshState();
}

void USkillSchoolTabWidget::HandleUnhovered()
{
	bHovered = false;
	RefreshState();
}

void USkillSchoolTabWidget::RefreshState()
{
	if (LabelText)
	{
		LabelText->SetText(Label);
		LabelText->SetColorAndOpacity(FSlateColor(
			bSelected
				? FLinearColor(0.56f, 1.0f, 0.88f, 1.0f)
				: FLinearColor(0.88f, 0.93f, 0.96f, 1.0f)));
	}

	if (TabButton)
	{
		TabButton->SetBackgroundColor(
			bSelected
				? FLinearColor(0.08f, 0.32f, 0.38f, 0.92f)
				: (bHovered
					? FLinearColor(0.08f, 0.20f, 0.28f, 0.82f)
					: FLinearColor(0.02f, 0.05f, 0.08f, 0.58f)));
	}

	if (IconSlot)
	{
		const ESkillIconSlotVisualState State = bHovered
			? ESkillIconSlotVisualState::Hovered
			: ESkillIconSlotVisualState::Normal;
		IconSlot->SetSlotData(IconTexture, State);
	}
}

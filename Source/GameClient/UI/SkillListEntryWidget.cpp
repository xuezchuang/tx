#include "UI/SkillListEntryWidget.h"

#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "InputCoreTypes.h"
#include "UI/SkillIconSlotWidget.h"

void USkillListEntryWidget::SetEntryData(
	const FSkillPanelEntryData& InEntry,
	UTexture2D* InIconTexture,
	const bool bInSelected)
{
	Entry = InEntry;
	IconTexture = InIconTexture;
	bSelected = bInSelected;
	RefreshState();
}

void USkillListEntryWidget::SetSelected(const bool bInSelected)
{
	bSelected = bInSelected;
	RefreshState();
}

void USkillListEntryWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	RefreshState();
}

void USkillListEntryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (BindButton)
	{
		BindButton->OnClicked.AddUniqueDynamic(
			this, &USkillListEntryWidget::HandleBindClicked);
	}
}

FReply USkillListEntryWidget::NativeOnMouseButtonDown(
	const FGeometry& InGeometry,
	const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton
		&& !Entry.SkillId.IsEmpty())
	{
		OnSkillSelected.Broadcast(Entry.SkillId);
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void USkillListEntryWidget::NativeOnMouseEnter(
	const FGeometry& InGeometry,
	const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	bHovered = true;
	RefreshState();
}

void USkillListEntryWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	bHovered = false;
	RefreshState();
}

void USkillListEntryWidget::HandleBindClicked()
{
	if (Entry.bUnlocked && !Entry.bPassive && Entry.bCanBind
		&& Entry.NumericSkillId > 0)
	{
		OnBindRequested.Broadcast(Entry.NumericSkillId);
	}
}

ESkillIconSlotVisualState USkillListEntryWidget::GetIconState() const
{
	if (!Entry.bUnlocked)
	{
		return ESkillIconSlotVisualState::Locked;
	}
	if (bHovered)
	{
		return ESkillIconSlotVisualState::Hovered;
	}
	return ESkillIconSlotVisualState::Normal;
}

void USkillListEntryWidget::RefreshState()
{
	if (IconSlot)
	{
		IconSlot->SetSlotData(IconTexture, GetIconState());
		IconSlot->SetRenderOpacity(Entry.bDimmed ? 0.42f : 1.0f);
	}

	if (NameText)
	{
		NameText->SetText(FText::FromString(Entry.DisplayName));
		NameText->SetColorAndOpacity(FSlateColor(
			Entry.bUnlocked
				? FLinearColor::White
				: FLinearColor(0.52f, 0.58f, 0.60f, 1.0f)));
	}

	if (SummaryText)
	{
		SummaryText->SetText(FText::FromString(Entry.SummaryText));
		SummaryText->SetColorAndOpacity(FSlateColor(
			Entry.bUnlocked
				? FLinearColor(1.0f, 0.58f, 0.22f, 1.0f)
				: FLinearColor(0.38f, 0.43f, 0.45f, 1.0f)));
	}

	if (LevelText)
	{
		LevelText->SetText(
			Entry.Level >= 0 ? FText::AsNumber(Entry.Level) : FText::GetEmpty());
		LevelText->SetColorAndOpacity(FSlateColor(
			Entry.bUnlocked
				? FLinearColor::White
				: FLinearColor(0.55f, 0.55f, 0.55f, 1.0f)));
	}

	if (RowBorder)
	{
		FLinearColor RowColor = FLinearColor::White;
		if (!Entry.bUnlocked || Entry.bDimmed)
		{
			RowColor = FLinearColor(0.65f, 0.70f, 0.72f, 0.92f);
		}
		else if (Entry.bPassive)
		{
			RowColor = FLinearColor(0.95f, 0.99f, 1.0f, 1.0f);
		}
		else if (bSelected)
		{
			RowColor = FLinearColor(0.90f, 0.98f, 1.0f, 1.0f);
		}
		else if (bHovered)
		{
			RowColor = FLinearColor(0.95f, 1.0f, 1.0f, 1.0f);
		}
		RowBorder->SetBrushColor(RowColor);
	}

	const bool bCanBind = Entry.bUnlocked && !Entry.bPassive && Entry.bCanBind
		&& Entry.NumericSkillId > 0;
	if (BindButton)
	{
		BindButton->SetBackgroundColor(FLinearColor::White);
		BindButton->SetIsEnabled(true);
		BindButton->SetVisibility(
			bCanBind
				? ESlateVisibility::Visible
				: ESlateVisibility::HitTestInvisible);
	}
	if (UWidget* ActiveImage = GetWidgetFromName(TEXT("BindButtonActiveImage")))
	{
		ActiveImage->SetVisibility(
			bCanBind
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Collapsed);
	}
	if (UWidget* DisabledImage = GetWidgetFromName(TEXT("BindButtonDisabledImage")))
	{
		DisabledImage->SetVisibility(
			bCanBind
				? ESlateVisibility::Collapsed
				: ESlateVisibility::HitTestInvisible);
	}
}

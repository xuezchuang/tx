#include "UI/DialogSideTabWidget.h"

#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"

void UDialogSideTabWidget::SetTabData(
	const FName InTabId,
	const FText& InLabel,
	const bool bInEnabled,
	const bool bInSelected)
{
	TabId = InTabId;
	Label = InLabel;
	bEnabled = bInEnabled;
	bSelected = bInSelected;
	RefreshState();
}

void UDialogSideTabWidget::SetSelected(const bool bInSelected)
{
	bSelected = bInSelected;
	RefreshState();
}

void UDialogSideTabWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (TabButton)
	{
		TabButton->OnClicked.AddUniqueDynamic(this, &UDialogSideTabWidget::HandleClicked);
		TabButton->OnHovered.AddUniqueDynamic(this, &UDialogSideTabWidget::HandleHovered);
		TabButton->OnUnhovered.AddUniqueDynamic(this, &UDialogSideTabWidget::HandleUnhovered);
	}
}

void UDialogSideTabWidget::HandleClicked()
{
	if (bEnabled && !TabId.IsNone())
	{
		OnTabClicked.Broadcast(TabId);
	}
}

void UDialogSideTabWidget::HandleHovered()
{
	bHovered = true;
	RefreshState();
}

void UDialogSideTabWidget::HandleUnhovered()
{
	bHovered = false;
	RefreshState();
}

void UDialogSideTabWidget::RefreshState()
{
	if (LabelText)
	{
		LabelText->SetText(MakeVerticalLabel(Label));
		LabelText->SetColorAndOpacity(FSlateColor(
			bSelected
				? FLinearColor(1.0f, 0.96f, 0.90f, 1.0f)
				: FLinearColor(0.96f, 0.66f, 0.10f, 1.0f)));
	}

	if (TabButton)
	{
		// Disabled pages remain visually legible; HandleClicked still rejects them.
		TabButton->SetIsEnabled(true);
		TabButton->SetBackgroundColor(
			bSelected
				? FLinearColor(0.08f, 0.008f, 0.006f, 0.42f)
				: (bHovered && bEnabled
					? FLinearColor(0.12f, 0.08f, 0.025f, 0.78f)
					: FLinearColor(0.01f, 0.018f, 0.025f, 0.68f)));
	}

	if (SelectionBar)
	{
		SelectionBar->SetBrushColor(
			bSelected
				? FLinearColor(0.92f, 0.04f, 0.025f, 1.0f)
				: FLinearColor::Transparent);
	}
}

FText UDialogSideTabWidget::MakeVerticalLabel(const FText& InLabel)
{
	const FString Source = InLabel.ToString();
	FString Vertical;
	for (int32 Index = 0; Index < Source.Len(); ++Index)
	{
		if (Index > 0)
		{
			Vertical += TEXT("\n");
		}
		Vertical += Source.Mid(Index, 1);
	}
	return FText::FromString(Vertical);
}

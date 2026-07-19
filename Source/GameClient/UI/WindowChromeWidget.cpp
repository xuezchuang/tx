#include "UI/WindowChromeWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"

void UWindowChromeWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	if (TitleText)
	{
		TitleText->SetText(WindowTitle);
	}
}

void UWindowChromeWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(
			this, &UWindowChromeWidget::HandleCloseClicked);
	}
}

void UWindowChromeWidget::NativeDestruct()
{
	if (CloseButton)
	{
		CloseButton->OnClicked.RemoveDynamic(
			this, &UWindowChromeWidget::HandleCloseClicked);
	}

	Super::NativeDestruct();
}

void UWindowChromeWidget::SetWindowTitle(const FText& InTitle)
{
	WindowTitle = InTitle;
	if (TitleText)
	{
		TitleText->SetText(WindowTitle);
	}
}

void UWindowChromeWidget::HandleCloseClicked()
{
	OnCloseRequested.Broadcast();
}

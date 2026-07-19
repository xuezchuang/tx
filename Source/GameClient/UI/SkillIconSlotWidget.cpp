#include "UI/SkillIconSlotWidget.h"

#include "Components/Image.h"
#include "Engine/Texture2D.h"

void USkillIconSlotWidget::SetSlotData(
	UTexture2D* InIconTexture,
	const ESkillIconSlotVisualState InVisualState)
{
	IconTexture = InIconTexture;
	VisualState = InVisualState;
	RefreshVisuals();
}

void USkillIconSlotWidget::SetVisualState(
	const ESkillIconSlotVisualState InVisualState)
{
	VisualState = InVisualState;
	RefreshVisuals();
}

void USkillIconSlotWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	RefreshVisuals();
}

void USkillIconSlotWidget::RefreshVisuals()
{
	if (IconImage)
	{
		IconImage->SetBrushFromTexture(IconTexture, true);

		const bool bDimmed = VisualState == ESkillIconSlotVisualState::Locked
			|| VisualState == ESkillIconSlotVisualState::Disabled;
		IconImage->SetColorAndOpacity(
			bDimmed
				? FLinearColor(0.22f, 0.30f, 0.34f, 0.72f)
				: FLinearColor::White);
	}

	if (FrameImage)
	{
		const bool bShowStateFrame = VisualState == ESkillIconSlotVisualState::Hovered;
		FrameImage->SetVisibility(
			bShowStateFrame
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Collapsed);

		if (bShowStateFrame)
		{
			FSlateBrush FrameBrush = FrameImage->GetBrush();
			FrameBrush.TintColor = FSlateColor(FLinearColor::Transparent);
			FrameBrush.OutlineSettings.Color = FSlateColor(
				FLinearColor(1.0f, 0.72f, 0.18f, 1.0f));
			FrameBrush.OutlineSettings.Width = 1.0f;
			FrameBrush.OutlineSettings.bUseBrushTransparency = false;
			FrameImage->SetBrush(FrameBrush);
			FrameImage->SetColorAndOpacity(FLinearColor::White);
		}
	}

	if (LockImage)
	{
		LockImage->SetVisibility(
			VisualState == ESkillIconSlotVisualState::Locked
				? ESlateVisibility::HitTestInvisible
				: ESlateVisibility::Collapsed);
	}

}

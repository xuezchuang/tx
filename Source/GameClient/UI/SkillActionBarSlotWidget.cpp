#include "UI/SkillActionBarSlotWidget.h"

#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

namespace
{
	const FLinearColor EmptyFrameColor(0.10f, 0.085f, 0.055f, 0.72f);
	const FLinearColor ReadyFrameColor(0.46f, 0.29f, 0.07f, 0.86f);
	const FLinearColor UnavailableFrameColor(0.035f, 0.040f, 0.045f, 0.78f);
}

bool USkillActionBarSlotWidget::IsRuntimeSkillSlot() const
{
	return ContentMode == ESkillActionBarSlotContentMode::RuntimeSkill;
}

bool USkillActionBarSlotWidget::IsPresentationReady() const
{
	return SlotFrame && SkillIconImage && CooldownOverlay && CooldownText && HotkeyText;
}

void USkillActionBarSlotWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	RefreshHotkey();
	if (ContentMode == ESkillActionBarSlotContentMode::AuthoredStatic || IsDesignTime())
	{
		RefreshAuthoredPresentation();
	}
	else
	{
		ClearBinding();
	}
}

void USkillActionBarSlotWidget::InitializeRuntimeSlot(const int32 InHotkeyIndex)
{
	HotkeyIndex = FMath::Clamp(InHotkeyIndex, 0, 10);
	RefreshHotkey();
}

bool USkillActionBarSlotWidget::MatchesBinding(
	const FString& InSkillId,
	const int64 InNumericSkillId) const
{
	return BoundSkillId == InSkillId && BoundNumericSkillId == InNumericSkillId;
}

void USkillActionBarSlotWidget::SetBinding(
	const FString& InSkillId,
	const int64 InNumericSkillId,
	UTexture2D* InIconTexture)
{
	BoundSkillId = InSkillId;
	BoundNumericSkillId = InNumericSkillId;
	ApplyIcon(InIconTexture, FVector2D::ZeroVector, FVector2D::ZeroVector);
	HideCooldown();
	SetVisualState(InIconTexture
		? ESkillActionBarSlotVisualState::Ready
		: ESkillActionBarSlotVisualState::Empty);
}

void USkillActionBarSlotWidget::ClearBinding()
{
	BoundSkillId.Reset();
	BoundNumericSkillId = 0;
	ApplyIcon(nullptr, FVector2D::ZeroVector, FVector2D::ZeroVector);
	HideCooldown();
	SetVisualState(ESkillActionBarSlotVisualState::Empty);
}

void USkillActionBarSlotWidget::ApplyRuntimeState(
	const bool bHasResources,
	const float RemainingSeconds,
	const float TotalDurationSeconds)
{
	if (BoundSkillId.IsEmpty())
	{
		HideCooldown();
		SetVisualState(ESkillActionBarSlotVisualState::Empty);
		return;
	}

	const bool bOnCooldown = RemainingSeconds > KINDA_SMALL_NUMBER;
	SetVisualState(!bHasResources
		? ESkillActionBarSlotVisualState::Unavailable
		: (bOnCooldown
			? ESkillActionBarSlotVisualState::Cooldown
			: ESkillActionBarSlotVisualState::Ready));
	SetCooldown(
		RemainingSeconds,
		TotalDurationSeconds > KINDA_SMALL_NUMBER
			? FMath::Clamp(RemainingSeconds / TotalDurationSeconds, 0.0f, 1.0f)
			: 0.0f);
}

const FString& USkillActionBarSlotWidget::GetBoundSkillId() const
{
	return BoundSkillId;
}

int64 USkillActionBarSlotWidget::GetBoundNumericSkillId() const
{
	return BoundNumericSkillId;
}

void USkillActionBarSlotWidget::SetVisualState(
	const ESkillActionBarSlotVisualState InVisualState)
{
	FLinearColor FrameColor = EmptyFrameColor;
	if (InVisualState == ESkillActionBarSlotVisualState::Ready)
	{
		FrameColor = ReadyFrameColor;
	}
	else if (InVisualState == ESkillActionBarSlotVisualState::Unavailable)
	{
		FrameColor = UnavailableFrameColor;
	}

	if (SlotFrame)
	{
		if (SlotFrame->Background.DrawAs == ESlateBrushDrawType::RoundedBox)
		{
			FSlateBrush Brush = SlotFrame->Background;
			Brush.OutlineSettings.Color = FSlateColor(FrameColor);
			SlotFrame->SetBrush(Brush);
			SlotFrame->SetBrushColor(FLinearColor::Transparent);
		}
		else
		{
			SlotFrame->SetBrushColor(FrameColor);
		}
	}

	if (SkillIconImage)
	{
		SkillIconImage->SetColorAndOpacity(
			InVisualState == ESkillActionBarSlotVisualState::Unavailable
				? FLinearColor(0.25f, 0.30f, 0.34f, 0.82f)
				: FLinearColor::White);
	}
}

void USkillActionBarSlotWidget::SetCooldown(
	const float RemainingSeconds,
	const float RemainingRatio)
{
	if (RemainingSeconds <= KINDA_SMALL_NUMBER || RemainingRatio <= 0.0f)
	{
		HideCooldown();
		return;
	}

	if (CooldownOverlay)
	{
		CooldownOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* OverlaySlot = Cast<UCanvasPanelSlot>(CooldownOverlay->Slot))
		{
			const float OverlaySize = FMath::Max(OverlaySlot->GetSize().X, 1.0f);
			OverlaySlot->SetSize(FVector2D(
				OverlaySize,
				OverlaySize * FMath::Clamp(RemainingRatio, 0.0f, 1.0f)));
		}
	}
	if (CooldownText)
	{
		CooldownText->SetText(FText::AsNumber(FMath::CeilToInt(RemainingSeconds)));
		CooldownText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void USkillActionBarSlotWidget::ApplyIcon(
	UTexture2D* InIconTexture,
	const FVector2D& UVMin,
	const FVector2D& UVMax)
{
	if (!SkillIconImage)
	{
		return;
	}
	if (!InIconTexture)
	{
		SkillIconImage->SetVisibility(ESlateVisibility::Hidden);
		return;
	}

	SkillIconImage->SetBrushFromTexture(InIconTexture, true);
	FSlateBrush Brush = SkillIconImage->GetBrush();
	if (UVMax.X > UVMin.X && UVMax.Y > UVMin.Y)
	{
		Brush.SetUVRegion(FBox2d(UVMin, UVMax));
	}
	else
	{
		Brush.SetUVRegion(FBox2d(ForceInit));
	}
	SkillIconImage->SetBrush(Brush);
	SkillIconImage->SetColorAndOpacity(FLinearColor::White);
	SkillIconImage->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void USkillActionBarSlotWidget::RefreshAuthoredPresentation()
{
	ApplyIcon(AuthoredIcon, AuthoredIconUVMin, AuthoredIconUVMax);
	HideCooldown();
	SetVisualState(AuthoredIcon
		? (ContentMode == ESkillActionBarSlotContentMode::AuthoredStatic
			? ESkillActionBarSlotVisualState::Static
			: ESkillActionBarSlotVisualState::Ready)
		: ESkillActionBarSlotVisualState::Empty);
}

void USkillActionBarSlotWidget::RefreshHotkey()
{
	if (!HotkeyText)
	{
		return;
	}
	if (HotkeyIndex <= 0)
	{
		HotkeyText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	HotkeyText->SetText(FText::FromString(
		HotkeyIndex == 10 ? TEXT("0") : FString::FromInt(HotkeyIndex)));
	HotkeyText->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void USkillActionBarSlotWidget::HideCooldown()
{
	if (CooldownOverlay)
	{
		CooldownOverlay->SetVisibility(ESlateVisibility::Hidden);
	}
	if (CooldownText)
	{
		CooldownText->SetText(FText::GetEmpty());
		CooldownText->SetVisibility(ESlateVisibility::Hidden);
	}
}

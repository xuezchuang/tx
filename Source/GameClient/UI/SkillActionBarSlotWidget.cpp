#include "UI/SkillActionBarSlotWidget.h"

#include "Character/PlayerCharacter.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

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

void USkillActionBarSlotWidget::InitializeRuntimeSlot(
	const int32 InActionBarSlotIndex,
	const int32 InHotkeyIndex)
{
	ActionBarSlotIndex = InActionBarSlotIndex;
	HotkeyIndex = FMath::Clamp(InHotkeyIndex, 0, 10);
	RefreshHotkey();
}

FReply USkillActionBarSlotWidget::NativeOnMouseButtonDown(
	const FGeometry& InGeometry,
	const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton
		&& IsRuntimeSkillSlot()
		&& ActionBarSlotIndex >= 0)
	{
		if (BoundNumericSkillId > 0)
		{
			APlayerController* PlayerController = GetOwningPlayer();
			APlayerCharacter* Player = PlayerController
				? Cast<APlayerCharacter>(PlayerController->GetPawn()) : nullptr;
			if (Player)
			{
				Player->CastSkillSlot(ActionBarSlotIndex);
			}
		}
		// Keep rejected or empty UI clicks from falling through to gameplay
		// input (for example the left-mouse basic attack binding).
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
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
	const bool bHasAvailableCharge,
	const float RemainingSeconds,
	const float TotalDurationSeconds,
	const int32 AvailableCharges,
	const int32 MaximumCharges)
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
			: (bHasAvailableCharge
				? ESkillActionBarSlotVisualState::Ready
				: ESkillActionBarSlotVisualState::Unavailable)));
	SetCooldown(
		RemainingSeconds,
		TotalDurationSeconds > KINDA_SMALL_NUMBER
			? FMath::Clamp(RemainingSeconds / TotalDurationSeconds, 0.0f, 1.0f)
			: 0.0f);
	if (!bOnCooldown)
	{
		ShowChargeCount(AvailableCharges, MaximumCharges);
	}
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
	if (RemainingSeconds <= KINDA_SMALL_NUMBER)
	{
		HideCooldown();
		return;
	}

	if (CooldownOverlay)
	{
		const bool bProgressDurationKnown = RemainingRatio > 0.0f;
		CooldownOverlay->SetVisibility(bProgressDurationKnown
			? ESlateVisibility::HitTestInvisible
			: ESlateVisibility::Collapsed);
		if (bProgressDurationKnown)
		{
			if (UCanvasPanelSlot* OverlaySlot =
				Cast<UCanvasPanelSlot>(CooldownOverlay->Slot))
			{
				const float OverlaySize = FMath::Max(
					OverlaySlot->GetSize().X, 1.0f);
				OverlaySlot->SetSize(FVector2D(
					OverlaySize,
					OverlaySize * FMath::Clamp(
						RemainingRatio, 0.0f, 1.0f)));
			}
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

void USkillActionBarSlotWidget::ShowChargeCount(
	const int32 AvailableCharges,
	const int32 MaximumCharges)
{
	if (!CooldownText || MaximumCharges <= 1)
	{
		return;
	}
	CooldownText->SetText(FText::AsNumber(
		FMath::Clamp(AvailableCharges, 0, MaximumCharges)));
	CooldownText->SetVisibility(ESlateVisibility::HitTestInvisible);
}

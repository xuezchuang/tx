#include "UI/UnitStatusWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Character/PlayerCharacter.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Config/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "MMO/MMOClientViewModelLibrary.h"
#include "Skill/SkillComponent.h"

void UUnitStatusWidget::InitializeForMode(const EUnitStatusWidgetMode InMode)
{
	Mode = InMode;
}

void UUnitStatusWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ManaBarWellWidget = WidgetTree ? WidgetTree->FindWidget(TEXT("ManaBarWell")) : nullptr;
	ManaBarFrameWidget = WidgetTree ? WidgetTree->FindWidget(TEXT("ManaBarFrame")) : nullptr;
	StaminaBarWellWidget = WidgetTree ? WidgetTree->FindWidget(TEXT("StaminaBarWell")) : nullptr;
	StaminaBarFrameWidget = WidgetTree ? WidgetTree->FindWidget(TEXT("StaminaBarFrame")) : nullptr;
	StatusIconBorders.Reset(MaximumStatusIcons);
	StatusIconTexts.Reset(MaximumStatusIcons);
	UUserWidget* StatusIconListWidget = Cast<UUserWidget>(
		WidgetTree ? WidgetTree->FindWidget(TEXT("StatusIconList")) : nullptr);
	const auto FindStatusIconWidget = [this, StatusIconListWidget](const FName WidgetName)
		-> UWidget*
	{
		if (StatusIconListWidget)
		{
			return StatusIconListWidget->GetWidgetFromName(WidgetName);
		}
		return WidgetTree ? WidgetTree->FindWidget(WidgetName) : nullptr;
	};
	for (int32 Index = 0; Index < MaximumStatusIcons; ++Index)
	{
		StatusIconBorders.Add(Cast<UBorder>(FindStatusIconWidget(
			FName(*FString::Printf(TEXT("StatusIcon%d"), Index)))));
		StatusIconTexts.Add(Cast<UTextBlock>(FindStatusIconWidget(
			FName(*FString::Printf(TEXT("StatusIconText%d"), Index)))));
	}
	SetVisibility(Mode == EUnitStatusWidgetMode::Player
		? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	RefreshView(0.0f);
}

void UUnitStatusWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshView(InDeltaTime);
}

void UUnitStatusWidget::RefreshView(const float DeltaTime)
{
	if (!BoundPlayer.IsValid())
	{
		const APlayerController* PlayerController = GetOwningPlayer();
		BoundPlayer = PlayerController ? Cast<APlayerCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	FMMOClientUnitStatusView View;
	const bool bHasView = Mode == EUnitStatusWidgetMode::Player
		? UMMOClientViewModelLibrary::BuildPlayerUnitStatusView(BoundPlayer.Get(), View)
		: UMMOClientViewModelLibrary::BuildTargetUnitStatusView(BoundPlayer.Get(), View);
	if (!bHasView || !View.bValid)
	{
		if (!IsDesignTime())
		{
			if (UWidget* StatusIconListWidget = WidgetTree
				? WidgetTree->FindWidget(TEXT("StatusIconList")) : nullptr)
			{
				StatusIconListWidget->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		if (Mode == EUnitStatusWidgetMode::Target)
		{
			SetVisibility(ESlateVisibility::Collapsed);
		}
		return;
	}

	SetVisibility(ESlateVisibility::HitTestInvisible);
	ApplyView(View, DeltaTime);
}

void UUnitStatusWidget::ApplyView(const FMMOClientUnitStatusView& View, const float DeltaTime)
{
	if (NameText) NameText->SetText(FText::FromString(View.DisplayName));
	if (LevelText) LevelText->SetText(FText::FromString(FString::Printf(TEXT("Lv.%d"), View.Level)));
	if (HealthValueText)
	{
		HealthValueText->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f"),
			View.Health.Current, View.Health.Maximum)));
	}

	const float InterpSpeed = DeltaTime > 0.0f ? 9.0f : 0.0f;
	DisplayedHealth = InterpSpeed > 0.0f
		? FMath::FInterpTo(DisplayedHealth, View.Health.Normalized, DeltaTime, InterpSpeed)
		: View.Health.Normalized;
	DisplayedMana = InterpSpeed > 0.0f
		? FMath::FInterpTo(DisplayedMana, View.Mana.Normalized, DeltaTime, InterpSpeed)
		: View.Mana.Normalized;
	DisplayedStamina = InterpSpeed > 0.0f
		? FMath::FInterpTo(DisplayedStamina, View.Stamina.Normalized, DeltaTime, InterpSpeed)
		: View.Stamina.Normalized;
	if (HealthBar) HealthBar->SetPercent(DisplayedHealth);
	if (ManaBar)
	{
		ManaBar->SetPercent(DisplayedMana);
		const ESlateVisibility ManaVisibility = View.bShowMana
			? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		ManaBar->SetVisibility(ManaVisibility);
		if (ManaBarWellWidget) ManaBarWellWidget->SetVisibility(ManaVisibility);
		if (ManaBarFrameWidget) ManaBarFrameWidget->SetVisibility(ManaVisibility);
	}
	if (StaminaBar)
	{
		StaminaBar->SetPercent(DisplayedStamina);
		const ESlateVisibility StaminaVisibility = View.bShowStamina
			? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		StaminaBar->SetVisibility(StaminaVisibility);
		if (StaminaBarWellWidget) StaminaBarWellWidget->SetVisibility(StaminaVisibility);
		if (StaminaBarFrameWidget) StaminaBarFrameWidget->SetVisibility(StaminaVisibility);
	}
	if (PortraitFrameImage && Mode == EUnitStatusWidgetMode::Target)
	{
		PortraitFrameImage->SetColorAndOpacity(
			View.Disposition == EMMOClientTargetDisposition::Hostile
				? FLinearColor(1.0f, 0.62f, 0.62f, 1.0f)
				: FLinearColor::White);
	}

	constexpr int32 MaximumVisibleStatusEffects = 3;
	const int32 VisibleEffectCount = FMath::Min(
		View.StatusEffects.Num(), MaximumVisibleStatusEffects);
	const int32 OverflowCount = FMath::Max(
		0, View.StatusEffects.Num() - MaximumVisibleStatusEffects);
	const UGameInstance* GameInstance = BoundPlayer.IsValid()
		? BoundPlayer->GetGameInstance() : nullptr;
	const UConfigManager* ConfigManager = GameInstance
		? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	const USkillComponent* SkillComponent = BoundPlayer.IsValid()
		? BoundPlayer->GetSkillComponent() : nullptr;
	const int64 ServerNowMs = SkillComponent
		? SkillComponent->GetAuthoritativeServerNowMs() : 0;
	if (UWidget* StatusIconListWidget = WidgetTree
		? WidgetTree->FindWidget(TEXT("StatusIconList")) : nullptr)
	{
		StatusIconListWidget->SetVisibility(View.StatusEffects.IsEmpty()
			? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}

	for (int32 Index = 0; Index < MaximumStatusIcons; ++Index)
	{
		const bool bStatusEffect = Index < VisibleEffectCount;
		const bool bOverflow = OverflowCount > 0 && Index == VisibleEffectCount;
		const bool bVisible = bStatusEffect || bOverflow;
		if (StatusIconBorders.IsValidIndex(Index) && StatusIconBorders[Index])
		{
			const ESlateVisibility IconVisibility = bVisible
				? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
			StatusIconBorders[Index]->SetVisibility(IconVisibility);
			if (UPanelWidget* IconSizeBox = StatusIconBorders[Index]->GetParent())
			{
				IconSizeBox->SetVisibility(IconVisibility);
			}
		}
		if (bVisible && StatusIconTexts.IsValidIndex(Index) && StatusIconTexts[Index])
		{
			if (bOverflow)
			{
				StatusIconTexts[Index]->SetText(FText::FromString(
					FString::Printf(TEXT("+%d"), OverflowCount)));
			}
			else
			{
				const FMMOClientStatusEffect& Effect = View.StatusEffects[Index];
				const FYijianStatusDefinition* Status = ConfigManager
					? ConfigManager->GetYijianStatusConfigByNumericId(Effect.EffectId) : nullptr;
				const FString BadgeText = Status
					? Status->DisplayName.Left(2)
					: FString::Printf(TEXT("%lld"), Effect.EffectId);
				FString RuntimeText;
				if (Effect.StackCount > 1)
				{
					RuntimeText = FString::Printf(TEXT("x%d"), Effect.StackCount);
				}
				if (Effect.ExpiresAtMs > 0 && ServerNowMs > 0)
				{
					const int64 RemainingMs = FMath::Max<int64>(
						0, Effect.ExpiresAtMs - ServerNowMs);
					const int64 RemainingSeconds = (RemainingMs + 999) / 1000;
					if (!RuntimeText.IsEmpty()) RuntimeText += TEXT("/");
					RuntimeText += FString::Printf(TEXT("%llds"), RemainingSeconds);
				}
				StatusIconTexts[Index]->SetText(FText::FromString(
					RuntimeText.IsEmpty()
						? BadgeText : BadgeText + TEXT("\n") + RuntimeText));
			}
		}
	}
}

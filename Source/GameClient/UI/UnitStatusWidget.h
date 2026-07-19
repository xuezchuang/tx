#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MMO/MMOClientViewModels.h"
#include "UnitStatusWidget.generated.h"

class APlayerCharacter;
class UBorder;
class UImage;
class UProgressBar;
class UTextBlock;
class UWidget;

UENUM()
enum class EUnitStatusWidgetMode : uint8
{
	Player,
	Target
};

UCLASS()
class GAMECLIENT_API UUnitStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "RPG|UI")
	void InitializeForMode(EUnitStatusWidgetMode InMode);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	static constexpr int32 MaximumStatusIcons = 6;

	void RefreshView(float DeltaTime);
	void ApplyView(const FMMOClientUnitStatusView& View, float DeltaTime);

	EUnitStatusWidgetMode Mode = EUnitStatusWidgetMode::Player;
	float DisplayedHealth = 1.0f;
	float DisplayedMana = 1.0f;
	float DisplayedStamina = 1.0f;

	TWeakObjectPtr<APlayerCharacter> BoundPlayer;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> ManaBarWellWidget;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> ManaBarFrameWidget;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> StaminaBarWellWidget;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> StaminaBarFrameWidget;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UImage> PortraitFrameImage;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> LevelText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> HealthValueText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UProgressBar> HealthBar;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UProgressBar> ManaBar;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UProgressBar> StaminaBar;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> StatusIconBorders;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> StatusIconTexts;
};

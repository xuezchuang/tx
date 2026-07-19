#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkillIconSlotWidget.generated.h"

class UImage;
class UTexture2D;

UENUM(BlueprintType)
enum class ESkillIconSlotVisualState : uint8
{
	Normal,
	Hovered,
	Selected,
	Locked,
	CanLearn,
	Disabled
};

UCLASS()
class GAMECLIENT_API USkillIconSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "RPG|UI|Skills")
	void SetSlotData(
		UTexture2D* InIconTexture,
		ESkillIconSlotVisualState InVisualState);

	UFUNCTION(BlueprintCallable, Category = "RPG|UI|Skills")
	void SetVisualState(ESkillIconSlotVisualState InVisualState);

protected:
	virtual void NativePreConstruct() override;

private:
	void RefreshVisuals();

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UImage> IconImage;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UImage> FrameImage;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UImage> LockImage;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> IconTexture;

	ESkillIconSlotVisualState VisualState = ESkillIconSlotVisualState::Normal;
};

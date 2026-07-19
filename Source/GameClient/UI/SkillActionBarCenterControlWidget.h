#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkillActionBarCenterControlWidget.generated.h"

class UButton;
class UImage;

UCLASS()
class GAMECLIENT_API USkillActionBarCenterControlWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> CenterPageButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> CenterExpandToggleButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> CenterExpandArrowImage;

	bool bExpanded = false;

	void RefreshExpandToggleVisual();

	UFUNCTION()
	void HandleExpandToggleClicked();
};

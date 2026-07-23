#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkillActionBarCenterControlWidget.generated.h"

class UButton;
class UImage;

DECLARE_MULTICAST_DELEGATE_OneParam(
	FOnSkillActionBarExpandedChangedSignature, bool);

UCLASS()
class GAMECLIENT_API USkillActionBarCenterControlWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	FOnSkillActionBarExpandedChangedSignature OnExpandedChanged;
	bool IsExpanded() const { return bExpanded; }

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

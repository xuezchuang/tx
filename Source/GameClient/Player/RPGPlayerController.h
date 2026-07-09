#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "RPGPlayerController.generated.h"

class USkillPanelWidget;

UCLASS()
class GAMECLIENT_API ARPGPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ARPGPlayerController();

protected:
	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USkillPanelWidget> SkillPanelWidget;

	UPROPERTY(EditDefaultsOnly, Category = "RPG|UI")
	TSubclassOf<USkillPanelWidget> SkillPanelWidgetClass;

	void ToggleSkillPanel();
	void ShowSkillPanel();
	void HideSkillPanel();
};

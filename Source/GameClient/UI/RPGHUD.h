#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RPGHUD.generated.h"

class USkillActionBarWidget;
class UUnitStatusWidget;

UCLASS()
class GAMECLIENT_API ARPGHUD : public AHUD
{
	GENERATED_BODY()

public:
	ARPGHUD();

	virtual void DrawHUD() override;

protected:
	virtual void BeginPlay() override;

private:
	void EnsureSkillActionBar();
	void EnsureUnitStatusWidgets();

	UPROPERTY(Transient)
	TObjectPtr<USkillActionBarWidget> SkillActionBarWidget;

	UPROPERTY(EditDefaultsOnly, Category = "RPG|UI")
	TSubclassOf<USkillActionBarWidget> SkillActionBarWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<UUnitStatusWidget> PlayerStatusWidget;

	UPROPERTY(Transient)
	TObjectPtr<UUnitStatusWidget> TargetStatusWidget;

	UPROPERTY(EditDefaultsOnly, Category = "RPG|UI")
	TSubclassOf<UUnitStatusWidget> PlayerStatusWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "RPG|UI")
	TSubclassOf<UUnitStatusWidget> TargetStatusWidgetClass;
};

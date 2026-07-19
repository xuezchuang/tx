#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkillActionBarExperienceWidget.generated.h"

class UImage;

UCLASS()
class GAMECLIENT_API USkillActionBarExperienceWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "RPG|UI|Action Bar")
	void SetExperiencePercent(float InPercent);

	UFUNCTION(BlueprintPure, Category = "RPG|UI|Action Bar")
	float GetExperiencePercent() const { return ExperiencePercent; }

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;

private:
	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UImage> ExperienceInkImage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (ClampMin = "0.0", ClampMax = "1.0", AllowPrivateAccess = "true"))
	float ExperiencePercent = 0.4f;

	void ApplyExperiencePercent();
};

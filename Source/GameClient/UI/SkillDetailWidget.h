#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/SkillPanelTypes.h"
#include "SkillDetailWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;

UCLASS()
class GAMECLIENT_API USkillDetailWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetEntryData(const FSkillPanelEntryData& InEntry);

private:
	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> SkillNameText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> RankText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UBorder> LockedOverlay;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UImage> LockImage;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> LockedLevelText;

};

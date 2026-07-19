#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkillSchoolTabWidget.generated.h"

class UButton;
class USkillIconSlotWidget;
class UTextBlock;
class UTexture2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnSkillSchoolSelected,
	int32,
	CategoryIndex);

UCLASS()
class GAMECLIENT_API USkillSchoolTabWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetCategoryData(
		int32 InCategoryIndex,
		const FText& InLabel,
		UTexture2D* InIconTexture,
		bool bInSelected);

	UPROPERTY(BlueprintAssignable, Category = "RPG|UI|Skills")
	FOnSkillSchoolSelected OnSchoolSelected;

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void HandleClicked();

	UFUNCTION()
	void HandleHovered();

	UFUNCTION()
	void HandleUnhovered();

	void RefreshState();

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UButton> TabButton;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<USkillIconSlotWidget> IconSlot;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> LabelText;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> IconTexture;

	FText Label;
	int32 CategoryIndex = INDEX_NONE;
	bool bSelected = false;
	bool bHovered = false;
};

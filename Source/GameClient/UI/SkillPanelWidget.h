#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkillPanelWidget.generated.h"

class UHorizontalBox;
class UImage;
class UTextBlock;
class UTexture2D;
class UVerticalBox;
class UWidget;

struct FSkillPanelEntryData
{
	FString SkillId;
	FString DisplayName;
	FString RankText;
	FString SummaryText;
	FString StatsText;
	FString MainDescription;
	FString DetailDescription;
	FString RequirementText;
	FString HintText;
	int32 Level = 0;
	bool bUnlocked = false;
	bool bPassive = false;
};

struct FSkillPanelCategoryData
{
	FString CategoryName;
	FString IconSkillId;
	TArray<FSkillPanelEntryData> Skills;
};

UCLASS()
class GAMECLIENT_API USkillPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	UFUNCTION(BlueprintCallable, Category = "RPG|UI")
	void OpenCategory(int32 CategoryIndex);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UImage> PanelFrameImage;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> CategoryBox;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> SkillListBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CategoryTitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SkillPointText;

	TArray<FSkillPanelCategoryData> Categories;
	int32 ActiveCategoryIndex = 0;
	bool bWidgetTreeBuilt = false;

	void BuildCategoryData();
	void BuildWidgetTree();
	void RefreshCategoryButtons();
	void RefreshSkillList();
	void AddCategoryButton(int32 CategoryIndex);
	void AddSkillRow(const FSkillPanelEntryData& SkillEntry);
	UWidget* BuildSkillTooltip(const FSkillPanelEntryData& SkillEntry);
	UTexture2D* LoadPanelFrameTexture() const;
	UTexture2D* LoadSkillIcon(const FString& SkillId) const;
	FString GetConfiguredSkillName(const FSkillPanelEntryData& SkillEntry) const;

	UFUNCTION()
	void OnCategoryOneClicked();

	UFUNCTION()
	void OnCategoryTwoClicked();

	UFUNCTION()
	void OnCategoryThreeClicked();

	UFUNCTION()
	void OnCloseClicked();
};
